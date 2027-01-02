# Sprint 13: the land's own scenery close up: trees by the biome, boulders on
# steep and high ground. Decoration, not state: nothing here is a resource or
# a thing the simulation tracks. It follows the land the core draws (the
# biome rule, the drawn ground) and gives way to the state the core does
# track: trees are cleared where the core has fields or many people
# (scenery.gdshader, CLEARABLE), and none stand on the sea or on cliffs.
#
# The known land is cut into tiles about 20 km across. A tile is sampled
# once (where its trees and stones stand) and kept until the ground under it
# changes; by its distance from the camera it draws at LOD0, at LOD1, or (trees)
# as low-poly crowns that give way to the forest texture. All tiles in one band draw
# through one MultiMesh per mesh, so the draw calls don't grow with the land.
class_name SceneryView
extends Node3D

const TILE_KM := 20.0
const SPACING_KM := 1.2             # the sampling grid inside a tile (up to two trees a sample)
# A Richer Landscape: bands by family class (High; every distance is scaled by
# GraphicsQuality.range_scale()). "bands" are km from the camera at which LOD0,
# LOD1 and CARD end; "blend" staggers each switch by that distance on either side;
# "fade" is the tail the last band thins out over; "cards" is whether there is a
# CARD band (ground cover and bank stones end at LOD1: the terrain's own ground
# texture carries them farther).
enum { CLASS_TREE, CLASS_ROCK, CLASS_COVER, CLASS_BANK }
# The ground shader paints the far forest, so each band ends where its detail stops showing: a
# 14 m tree is about 120 pixels tall at 170 m, 20 at 1 km and under 2 at 12 km (1080 lines, 40
# degrees). Past the coarse reach a tree is below a pixel.
const PAINTED_SPECS := [
	{"bands": [3.5, 6.0, 13.0], "blend": [0.3, 0.8, 2.0], "fade": 4.0, "cards": true},    # trees
	{"bands": [3.0, 8.0, 18.0], "blend": [0.3, 1.0, 2.0], "fade": 5.0, "cards": true},    # rocks
	{"bands": [1.4, 1.6, 1.6], "blend": [0.1, 0.2, 0.2], "fade": 0.3, "cards": false},    # ground cover
	{"bands": [1.4, 1.6, 1.6], "blend": [0.1, 0.2, 0.2], "fade": 0.3, "cards": false},    # bank stones
]
# True-scale scenery: the coarse tiles above place about a tree for every square km (each tile is
# sampled on a 1.2 km grid), which suits a far view and leaves a forest bare at street height. The
# fine tiles stand around the camera: about 0.6 km across, sampled on a 24 m grid, with the
# stand densities a forest, woodland or savanna really has (FINE_DENSITY). They are held while the
# camera is within FINE bands of them; the coarse trees, rocks and cover give way inside the
# fine reach (_apply_bands), so no tree is drawn twice.
const FINE_BIT := 8                 # a fine tile's key x is FINE_BIT + its cube face
const FINE_TILES := 16384           # fine tiles across a cube face (0.6 km on Earth)
const FINE_STEPS := 25              # samples across a fine tile (24 m on Earth)
const FINE_PER_FRAME := 8           # fine tiles queued a frame (sampled on WorkerThreadPool)
const FINE_MAX := 400               # fine tiles held before the farthest are forgotten
const FINE_REBUILD_S := 0.12        # the fine buffers are rebuilt at most this often
const FINE_PAINTED_SPECS := [
	{"bands": [0.32, 0.72, 3.4], "blend": [0.03, 0.12, 0.3], "fade": 0.5, "cards": true},    # trees
	{"bands": [0.40, 1.2, 2.8], "blend": [0.06, 0.2, 0.3], "fade": 0.5, "cards": true},     # rocks
	{"bands": [0.16, 0.60, 0.60], "blend": [0.03, 0.08, 0.08], "fade": 0.12, "cards": false},  # ground cover
	{"bands": [0.20, 0.60, 0.60], "blend": [0.03, 0.08, 0.08], "fade": 0.12, "cards": false},  # bank stones
]
# Trees per km2 of fine land by biome row (the family mixes are PLANTS'): a forest stands at about
# one tree to a 13 m square, open woodland and savanna far fewer.
const FINE_DENSITY := {
	3: 80.0, 4: 8000.0, 5: 8.0, 6: 14.0, 7: 90.0, 8: 7500.0, 9: 9000.0, 10: 7.0, 11: 1500.0, 12: 420.0, 13: 6500.0, 14: 9500.0, 15: 3400.0,
}
const COVER_FINE_PER_SAMPLE := 9    # candidate ground-cover places a fine sample
const BANK_FINE_KEEP := 0.012       # of the bank candidates a fine sample tries, the share kept (about 130 to a km of bank)
const FINE_CARD_GROW := 1.3         # fine tree cards are drawn this much larger, so a stand's crowns merge into a canopy
const STAND_KM := 0.32              # how far one stand of a wood runs before its kinds and their height change
const STAND_STRAYS := 0.3           # the share of a wood's trees that stand among other kinds
const FINE_CORE := 0.15             # the share of a tree's crown width the fine fit keeps clear round it
const FAR_TILE := 1 << 12          # in a tile's band bits: it lies far out, its tree cards use the thinned set
const FAR_TILE_FRAC := 0.8
const FAR_COMMIT_MS := 1500
const PAINTED_THIN_KM := 8.0        # the far tree card thins out from here to its outer edge (scenery.gdshader thin_range)
const TILE_REACH := TILE_KM * 0.73     # tile diagonal from its centre, including placement jitter
const TILES_PER_FRAME := 4          # coarse tiles queued a frame (sampled on WorkerThreadPool)
const MAX_SAMPLE_TASKS := 12        # cap in-flight WorkerThreadPool sampling tasks
const RESCAN_S := 0.35
const REBUILD_SLICE_US := 250
const SCAN_SLICE_US := 200          # a frame's share of the tile scan
const REBUILD_S := 0.35             # new tiles and band changes are drawn at most this often
# Each tile's instances are stored about the tile's centre (exact in float32) and each mesh's node
# stands at a draw anchor near the camera's floating origin, the tiles shifted to it as they are
# joined: the GPU then sums small numbers, good to millimetres, where planet-space float32 is good
# to 0.4 m. When the floating origin moves this far (planet radii, about 13 km) from the anchor,
# everything is joined again about the new one.
const REANCHOR := 0.004
const UPLOAD_US := 300             # buffer uploads a frame (µs)
const MAX_TILES := 2600             # tiles held before the farthest out of sight are forgotten

const DRY_MIN_M := 2.0              # a sample is land when the drawn ground stands this far above the sea
const TREE_RIVER_KM := 0.008
const STONE_RIVER_KM := 0.4
const GALLERY_KM := 0.090           # how far from the water the gallery wood reaches
const GALLERY_KEEP_KM := 0.060      # and how near it no field clears it
const GALLERY_PER_SAMPLE := 8       # places tried a fine sample: three for trees, the rest for bushes
const BUSH_SINK := 4.2              # a bush is a broadleaf's crown sitting on the ground: its stem this far (model metres) below
const GALLERY_BIOMES := [4, 7, 8, 9, 11, 12, 13, 14]

const SWAY := 128
const CLEARABLE := 32
const DECIDUOUS := 256
const PURPLE := 32768
const BUFF_RED := 65536     # desert rocks on sandstone and sand: red-buff
const BUFF_PALE := 131072   # other desert rock: paler buff

# Biome (row) -> [trees per km2, [[family, variant, weight], ...]].
const PLANTS := {
	3: [0.10, [["tree_scrub", "young", 0.6], ["tree_conifer", "young", 0.4]]],
	4: [1.05, [["tree_conifer", "mature", 0.52], ["tree_conifer", "old", 0.2], ["tree_conifer", "young", 0.22], ["tree_broadleaf", "young", 0.06]]],
	5: [0.05, [["tree_scrub", "young", 1.0]]],
	6: [0.07, [["tree_scrub", "young", 0.6], ["tree_scrub", "mature", 0.4]]],
	7: [0.10, [["tree_broadleaf", "mature", 0.35], ["tree_broadleaf", "old", 0.15], ["tree_scrub", "mature", 0.5]]],
	8: [0.95, [["tree_broadleaf", "mature", 0.45], ["tree_broadleaf", "old", 0.13], ["tree_broadleaf", "young", 0.15],
		["tree_conifer", "mature", 0.2], ["tree_conifer", "old", 0.07]]],
	9: [1.2, [["tree_conifer", "mature", 0.42], ["tree_conifer", "old", 0.25], ["tree_broadleaf", "mature", 0.22], ["tree_broadleaf", "young", 0.11]]],
	10: [0.03, [["tree_scrub", "young", 0.75], ["tree_palm", "mature", 0.25]]],
	11: [0.38, [["tree_scrub", "mature", 0.5], ["tree_scrub", "young", 0.3], ["tree_scrub", "old", 0.2]]],
	12: [0.2, [["tree_scrub", "old", 0.68], ["tree_palm", "mature", 0.1], ["tree_broadleaf", "mature", 0.22]]],
	13: [0.9, [["tree_broadleaf", "mature", 0.48], ["tree_broadleaf", "old", 0.14], ["tree_broadleaf", "young", 0.1],
		["tree_palm", "mature", 0.18], ["tree_palm", "young", 0.1]]],
	14: [1.2, [["tree_broadleaf", "mature", 0.44], ["tree_broadleaf", "old", 0.2], ["tree_palm", "mature", 0.2],
		["tree_palm", "old", 0.1], ["tree_palm", "young", 0.06]]],
	# The glass wood (WondersView.GLASS_ROW; no cell has this biome): open, so that the light comes down through it.
	# Its trees are placed as broadleaves and swapped after the fit, as every species is.
	15: [0.85, [["tree_broadleaf", "mature", 0.46], ["tree_broadleaf", "old", 0.24], ["tree_broadleaf", "young", 0.30]]],
}
const DECIDUOUS_BIOMES := [4, 7, 8, 9]
const FOREST_BIOMES := [4, 8, 9, 13, 14, 15]
# A Wider World: more species, shown in place of trees the mixes above already place. A tree is
# placed and fitted (SimCore.scenery_fit_tile) as its family, so where trees stand and how many is
# unchanged; it carries the species in its flags (SPECIES_SHIFT) and split_species moves it to the
# species' mesh after the fit. Biome -> family -> [[species, share of that family's trees]].
# Otherworlds (otherworld.gd) use the same way for their strange growths and stones: on a planet
# unlike Earth a share of the trees, and of the rocks, carry one of the later codes. A code naming a
# whole key ("oddrock/...") replaces the rock outright; a family keeps the tree's age.
const SPECIES := ["", "tree_birch", "tree_willow", "tree_cypress", "tree_baobab", "tree_kapok",
	"tree_spire", "tree_bladder", "tree_cushion", "tree_creeper", "tree_parasol", "tree_puffball", "tree_lantern",
	"tree_crystal", "tree_pipes", "tree_corkscrew", "tree_fan", "tree_hoop",
	"oddrock/pillar", "oddrock/cairn", "oddrock/pancake", "oddrock/honeycomb", "oddrock/geode", "oddrock/shards",
	"oddrock/ice_spire", "oddrock/ring_arch",
	"tree_glasswood", "glassfall/stem", "glassfall/slates", "glassfall/stump", "saltform/thrust", "saltform/chimney"]
const SPECIES_SHIFT := 19               # flag bits 19 to 23 (the shader reads none of them; a float holds them exactly)
const SPECIES_MASK := 31 << 19
const ODD_TREE_SHARE := 0.6             # of the trees, at full strangeness
const ODD_ROCK_SHARE := 0.55            # of the rocks
const SWAPS := {
	3: {"tree_conifer": [[1, 0.4]]},                                   # tundra: birch
	4: {"tree_conifer": [[1, 0.14]], "tree_broadleaf": [[1, 1.0]]},     # boreal: birch
	6: {"tree_scrub": [[3, 0.2]]},                                     # temperate desert: cypress
	7: {"tree_broadleaf": [[1, 0.3]]},                                 # grassland: birch
	8: {"tree_broadleaf": [[1, 0.15]]},                                # temperate forest: birch
	10: {"tree_scrub": [[3, 0.1]]},                                    # hot desert: cypress
	11: {"tree_scrub": [[3, 0.22]]},                                   # shrubland: cypress
	12: {"tree_broadleaf": [[4, 0.6]], "tree_scrub": [[4, 0.06]]},     # savanna: baobab
	13: {"tree_broadleaf": [[5, 0.08]]},                               # seasonal forest: kapok
	14: {"tree_broadleaf": [[5, 0.16]]},                               # tropical rainforest: kapok
	15: {"tree_broadleaf": [[26, 1.0]]},                               # glass wood: glass trees, all of them
}
const WILLOW_BIOMES := [7, 8, 11, 13]   # where broadleaves by the water are often willows
const WILLOW_KM := 2.5                  # within this of a river's bank
const WILLOW_SHARE := 0.6
const ROCKS := ["rounded", "slab", "split"]

const COVER_SCALE := {   # authored variation, capped at the model size on placement
	"grass": [2.4, 3.6], "flowers": [2.2, 3.0], "shrub": [1.6, 2.4], "reeds": [1.2, 1.8], "cactus": [1.4, 2.2], "deadwood": [1.0, 1.4],
}
const BANK_NEAR_KM := 0.06           # bank stones and reeds stand from the water's edge out to this band
const BANK_FAR_KM := 0.62
const COVER_BIOME := {   # biome -> chance a ground-cover place holds something (before the fields below)
	3: 0.45, 4: 0.45, 5: 0.12, 6: 0.14, 7: 0.90, 8: 0.60, 9: 0.75, 10: 0.04, 11: 0.70, 12: 0.85, 13: 0.60, 14: 0.70, 15: 0.34,
}
const COVER_PER_SAMPLE := 6          # candidate ground-cover places a sample (kept few: each tile has 289 samples)
const BANK_PER_SAMPLE := 6

var main: Node
var _mmi := {}                  # "<family>/<variant>/<LOD>" -> MultiMeshInstance3D
var _tiles := {}                # Vector3i(face, tx, ty) -> {"centre": Vector3, "items": {variant key: PackedFloat32Array}}
var _pending := {}              # Vector3i -> true while a worker places it
var _done := {}                 # results from the workers (under _lock)
var _lock := Mutex.new()
var _geo_key := ""
var _lot := 0                    # counts up with every clear: a tile asked for before it is not drawn after
var _ages_key := ""             # in the ages of life: the land and climate the plants were placed for
var _planet_km := 6371.0
var _biomes := PackedByteArray()  # texture B (half floats: the biome in the first)
var _bands_key := ""
var _scan_ms := 0
var _last_cam := Vector3.ZERO
var _wanted: Array = []         # tiles to sample, nearest first
var _assign := {}               # Vector3i -> bitset of the bands its instances may draw
var enabled := true
var instances_drawn := 0
var _dirty := false
var _rebuild_ms := 0
var _tile_serial := 0
var _seen_version := -1
var _uploads := {}                  # mesh key -> [signature, tile parts] to be uploaded
var _mk_sig := {}               # mesh key -> the tiles and bands its buffer holds
var _band_spec_key := ""
var _far_commit_ms := 0
var _tasks: Array = []              # worker task ids, each waited for once finished
var _rb := {}                       # a sliced rebuild under way
var _up := {}                       # the buffer being joined for upload
var _draw_at := Vector3.ZERO        # the draw anchor (see REANCHOR)
var _sc_on := false              # a sliced scan is under way
var _sc := {}
static var _variants_cache := {}
var _item_meta := {}
var _asset_bounds := {}
var _fit_meta := {}
var _fit_meta_fine := {}               # the same models with a tree's footprint cut to its core: crowns of a stand may touch
var _clearance_seen := -1
var _otherworld := {}                # Otherworld.profile of the planet the tiles were placed for
var _fmmi := {}                      # the fine tiles' MultiMeshes: "<family>/<variant>/q<0..3>/<LOD>" -> MultiMeshInstance3D
var _fmats := {}                     # base fine mesh key "<family>/<variant>/<LOD>" -> ShaderMaterial (buckets created lazily)
var _fsplit := Vector3i(-1, 0, 0)    # fine tile quadrant split (face, y, z) around camera for frustum culling
var _ftiles := {}                    # Vector3i(FINE_BIT + face, tx, ty) -> tile, as _tiles
var _fassign := {}                   # fine tile -> bands it may draw
var _fwanted: Array = []
var _fdirty := false
var _fsig := ""
var _frebuild_ms := 0
var _fitem_meta := {}
var fine_instances := 0              # fine instances held in the buffers
var groves := GroveView.new()        # the forest past the fine trees
var _shadow_casters: Array[MultiMeshInstance3D] = []
var _shadows_low_alt := true


# The class of a family: how it is placed, banded and drawn.
static func class_of(fam: String) -> int:
	if fam.begins_with("tree_"):
		return CLASS_TREE
	if fam == "bank_stones":
		return CLASS_BANK
	if SceneryAssets.COVER_FAMILIES.has(fam):
		return CLASS_COVER
	return CLASS_ROCK


static func _high_foliage() -> bool:
	return GraphicsQuality.level() == GraphicsQuality.HIGH


static func class_spec(cls: int, rs: float, fine := false) -> Dictionary:
	var sp: Dictionary = FINE_PAINTED_SPECS[cls] if fine else PAINTED_SPECS[cls]
	if fine and _high_foliage() and (cls == CLASS_COVER or cls == CLASS_BANK):
		sp = {"bands": [0.22, 0.95, 0.95], "blend": [0.04, 0.12, 0.12], "fade": 0.18, "cards": false}
	var b: Array = sp["bands"]
	var bl: Array = sp["blend"]
	return {
		"bands": [float(b[0]) * rs, float(b[1]) * rs, float(b[2]) * rs],
		"blend": [float(bl[0]) * rs, float(bl[1]) * rs, float(bl[2]) * rs],
		"fade": float(sp["fade"]) * rs,
		"n": 3 if sp["cards"] else 2,
	}


func setup(main_node: Node) -> void:
	main = main_node
	name = "Scenery"
	var density := PackedFloat32Array()
	density.resize(16)
	for biome in PLANTS:
		density[biome] = PLANTS[biome][0]
	main.region_view.set_tree_density(density)
	SceneryAssets.load_all()
	add_child(groves)
	groves.setup(main, self)
	var stone_mat := SceneryAssets.material(main, 3)
	for key in SceneryAssets.keys():
		var fam: String = key.get_slice("/", 0)
		if SceneryAssets.GLASS.has(fam):
			_make(key, SceneryAssets.glass_material(main, fam))
			_fmats[key] = SceneryAssets.glass_material(main, fam)
		elif fam.begins_with("tree_"):
			var plant_mat := SceneryAssets.plant_material(main, fam)
			_make(key, plant_mat)
			_fmats[key] = plant_mat
		elif SceneryAssets.ROCK_FAMILIES.has(fam):
			if class_of(fam) == CLASS_BANK and String(key).ends_with("CARD"):
				continue
			_make(key, stone_mat)
			_fmats[key] = stone_mat
		elif SceneryAssets.COVER_FAMILIES.has(fam):
			if not String(key).ends_with("CARD"):
				var cover_mat := SceneryAssets.plant_material(main, fam)
				_make(key, cover_mat)
				_fmats[key] = cover_mat
	# Stable model bounds are shared by fitting workers and every draw tier.
	var keys := fit_order(_asset_bounds.keys())
	var positions := PackedVector3Array()
	var sizes := PackedVector3Array()
	var broad := PackedByteArray()
	var reeds := PackedByteArray()
	for key in keys:
		var family := String(key).get_slice("/", 0)
		positions.append(_asset_bounds[key].position)
		sizes.append(_asset_bounds[key].size)
		broad.append(int(class_of(family) in [CLASS_TREE, CLASS_ROCK]))
		reeds.append(int(family == "reeds"))
	_fit_meta = {"models": PackedStringArray(keys), "positions": positions, "sizes": sizes, "broad": broad, "reeds": reeds}
	# The fit keeps the first of two overlapping footprints. A tree's footprint is its crown, so trees
	# kept a crown apart cover only about a quarter of a forest floor: the fine tiles fit the trees by
	# their cores (FINE_CORE of the crown, at its base), and crowns overlap a little as they do in a stand.
	var core_positions := positions.duplicate()
	var core_sizes := sizes.duplicate()
	# The native reeds mask exempts shoreline models from the 20 m
	# river setback. Keep the ordinary mask on the other presets.
	var margin_models := reeds.duplicate()
	for n in keys.size():
		var family := String(keys[n]).get_slice("/", 0)
		# Single trees have already passed TREE_RIVER_KM at their roots.
		# Keep the wider buffer for stands with offsets from the origin.
		if family in ["bank_stones", "tree_conifer", "tree_broadleaf", "tree_palm"]:
			margin_models[n] = 1
		# A thicket can interlock above the bank. Fit by the root clumps so
		# the large tilted bounding boxes don't space bushes like fence posts.
		var fraction := FINE_CORE if class_of(family) == CLASS_TREE else 1.0
		if keys[n] == "reeds/osier":
			fraction = 0.36
		if fraction < 1.0:
			var sz: Vector3 = sizes[n]
			core_sizes[n] = sz * fraction
			core_positions[n] = (positions[n] as Vector3) + Vector3(sz.x, 0.0, sz.z) * ((1.0 - fraction) * 0.5)
	_fit_meta_fine = {"models": _fit_meta.models, "positions": core_positions, "sizes": core_sizes, "broad": broad, "reeds": reeds, "margin_models": margin_models}
	_apply_bands(true)


# The order the fitter walks the models in, by class. It keeps the first of two overlapping models,
# so this order decides which trees stand. sort_custom is not stable: any key added to the sort
# reshuffles the families within a class. The species never reach the fit (split_species runs after
# it), so they stay out of the sort and follow it: the trees the fit keeps stay as they were.
static func fit_order(all_keys: Array) -> Array:
	var keys := []
	var species_keys := []
	for key in all_keys:
		(species_keys if swapped_in(String(key).get_slice("/", 0)) else keys).append(key)
	keys.sort_custom(func(a, b): return class_of(a.get_slice("/", 0)) < class_of(b.get_slice("/", 0)))
	keys.append_array(species_keys)
	return keys


# A family only split_species brings in (a species or an otherworld's growth or stone): never fitted.
static func swapped_in(fam: String) -> bool:
	return fam in ["oddrock", "glassfall", "saltform"] or SPECIES.has(fam)


func _make(key: String, mat: ShaderMaterial, fine := false) -> void:
	var inst := MultiMeshInstance3D.new()
	if key.begins_with("tree_") and key.ends_with("/LOD0"):
		inst.lod_bias = 3.0
	inst.name = ("fine_" if fine else "") + key.replace("/", "_")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = false
	mm.use_custom_data = true
	mm.mesh = SceneryAssets.mesh(key)
	inst.multimesh = mm
	if not key.ends_with("/CARD") and not fine:
		var base := key.substr(0, key.length() - 5)
		var bounds := mm.mesh.get_aabb()
		_asset_bounds[base] = bounds.merge(_asset_bounds[base]) if _asset_bounds.has(base) else bounds
	inst.material_override = mat
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	inst.visible = false   # shown once it holds instances (_upload)
	add_child(inst)
	if fine:
		_fmmi[key] = inst
	else:
		_mmi[key] = inst


func _ensure_fine_mmi(base_key: String, bucket: int) -> String:
	var slash := base_key.rfind("/")
	var bkey := "%s/q%d%s" % [base_key.substr(0, slash), bucket, base_key.substr(slash)]
	if _fmmi.has(bkey):
		return bkey
	if not _fmats.has(base_key):
		return ""
	var inst := MultiMeshInstance3D.new()
	if base_key.begins_with("tree_") and base_key.ends_with("/LOD0"):
		inst.lod_bias = 3.0
	inst.name = "fine_" + bkey.replace("/", "_")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = false
	mm.use_custom_data = true
	mm.mesh = SceneryAssets.mesh(base_key)
	inst.multimesh = mm
	inst.material_override = _fmats[base_key]
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	inst.visible = false
	add_child(inst)
	_fmmi[bkey] = inst
	_set_band_params(inst, bkey, GraphicsQuality.range_scale(), true)
	return bkey


func clear() -> void:
	# What is still being placed is not waited for (it stopped the picture for up to a quarter of a second
	# where the land was laid out anew under a moving camera): it belongs to the lot before and is left out.
	_reap_tasks(false)
	_lot += 1
	_sc_on = false
	_rb = {}
	_up = {}
	_tiles.clear()
	_pending.clear()
	_lock.lock()
	_done.clear()
	_lock.unlock()
	_bands_key = ""
	_geo_key = ""
	_assign.clear()
	_mk_sig.clear()
	_uploads.clear()
	for k in _mmi:
		(_mmi[k] as MultiMeshInstance3D).multimesh.instance_count = 0
		(_mmi[k] as MultiMeshInstance3D).visible = false
	_clear_fine()
	groves.clear()
	instances_drawn = 0


# Nothing is left to place or to draw round the camera. (It never stops looking for more.)
func settled() -> bool:
	return not (_dirty or _fdirty) and _wanted.is_empty() and _fwanted.is_empty() and _pending.is_empty() and _tasks.is_empty() \
		and _uploads.is_empty() and _rb.is_empty() and _up.is_empty() and groves.settled()


func _clear_fine() -> void:
	_ftiles.clear()
	_fassign.clear()
	_fwanted.clear()
	_fsplit = Vector3i(-1, 0, 0)
	_fsig = ""
	_fdirty = false
	fine_instances = 0
	for k in _fmmi:
		(_fmmi[k] as MultiMeshInstance3D).multimesh.instance_count = 0
		(_fmmi[k] as MultiMeshInstance3D).visible = false


func _process(_delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	_step()
	main._prof("scenery", t0)


func _step() -> void:
	var rv = main.region_view
	# In the ages of life the land has its stones from the start, and its plants as they come (globe_common stand_grown).
	var ages: bool = main.in_ages() or (main.journey != null and main.journey.before_people())
	if not enabled or not rv.low or main.is_thematic() or main.state.is_empty() or not (ages or (main.locked() and main.society_view.visible)):
		if visible:
			visible = false
		return
	visible = true
	# The frame a snapshot arrives on is already the heaviest: the scenery waits a frame.
	var version: int = main.state.get("version", -1)
	if version != _seen_version:
		_seen_version = version
		return
	# The ground's placing: the patch, its exaggeration, reshaped land.
	var so: Dictionary = main.state.get("society", {})
	# Low thins ground cover, High adds river groves. Rebuild on either transition.
	var geo := "%d|%.3f|%d|%d|%d|%d|%d" % [rv.side, main.globe.exaggeration_now,
		int(so.get("land_serial", 0)), int(main.state.get("grid_generation", -1)), main.society_view.river_geometry_serial, GroundKind.serial,
		GraphicsQuality.level()] + "|%d" % main.wonders.serial
	# The planet's strangeness re-places the land only when a trait or its quarter-step changes.
	var ow := Otherworld.profile(main.state)
	geo += "|" + Otherworld.key(ow)
	if main.in_ages():
		# The player may shape the land and its climate here: what grows where follows, once it has settled.
		if int(main.state["journey"]["settling"]) == 0:
			_ages_key = "%d|%d" % [int(main.state.get("terrain_serial", 0)), int(main.state["journey"]["stage"]) * 1000 + int(main.state["journey"]["edits"])]
		geo += "|" + _ages_key
	if geo != _geo_key:
		_otherworld = ow
		clear()
		_geo_key = geo
		_planet_km = main.state.get("params", {}).get("radius_km", 6371.0)
		_biomes = main.sim.get_texture_b()
		_apply_bands(true)
	else:
		_apply_bands(false)
	_collect()
	var clearances: int = main.society_view.places.clearance_serial + main.sim.town_ground_serial() + main.beast_view.clear_serial   # each only counts up
	if _clearance_seen != clearances:
		_clearance_seen = clearances
		_bands_key = ""
		_rb.clear()
		_dirty = true
		_fsig = ""
		_fdirty = true
	var origin: Vector3 = main.rig.world_origin
	if origin != _draw_at and (origin == Vector3.ZERO or origin.distance_to(_draw_at) > REANCHOR):
		var big_jump := _draw_at == Vector3.ZERO or origin == Vector3.ZERO or origin.distance_to(_draw_at) > 0.05
		_draw_at = origin
		_bands_key = ""
		_rb.clear()
		_dirty = true
		_mk_sig.clear()
		_fsig = ""
		_fdirty = true
		if big_jump:
			# world_root.position = -u_world_origin, so existing MultiMeshes keep their exact planet-space
			# MODEL_MATRIX at their previous mmi.position while sliced rebuild/upload re-anchors from CPU
			# tile data without stalling Vulkan with a GPU buffer readback.
			_rebuild_ms = 0
			_frebuild_ms = 0
	var cam: Camera3D = main.rig.camera
	if cam == null:
		return
	var now := Time.get_ticks_msec()
	# The scan takes its slice, and one of rebuild, upload and request its own besides: a panning
	# camera keeps the scan busy, and the tiles still get placed, drawn and uploaded.
	if _sc_on:
		var ts := Time.get_ticks_usec()
		_scan_step(true)
		main._prof("scenery_scan", ts)
	elif now - _scan_ms >= RESCAN_S * 1000.0 or main.rig.eye().distance_to(_last_cam) * _planet_km > 8.0:
		_scan_ms = now
		_last_cam = main.rig.eye()
		var ts := Time.get_ticks_usec()
		_scan_begin(cam)
		_scan_fine(cam)
		main._prof("scenery_scan", ts)
	if _fdirty and now - _frebuild_ms >= FINE_REBUILD_S * 1000.0:
		_frebuild_ms = now
		_fdirty = false
		var tf := Time.get_ticks_usec()
		_rebuild_fine()
		main._prof("scenery_fine_rebuild", tf)
	if not _rb.is_empty():
		_rebuild_if_changed()
	elif _dirty and now - _rebuild_ms >= REBUILD_S * 1000.0:
		_rebuild_ms = now
		_dirty = false
		_rebuild_if_changed()
	elif not _uploads.is_empty() or not _up.is_empty():
		_upload()
	else:
		_request()
	_request_fine()
	groves.step(_draw_at, _clearance_seen)


func apply_quality() -> void:
	# Close-view transitions also call this. Keep the rescan, but reuse
	# the existing distance bands when the preset and radius still match.
	_apply_bands(false)
	groves.apply_quality()
	_bands_key = ""
	_scan_ms = 0
	_dirty = true


func set_shadow_altitude(altitude: float) -> void:
	var want := altitude < 0.06
	if want == _shadows_low_alt:
		return
	_shadows_low_alt = want
	var mode := GeometryInstance3D.SHADOW_CASTING_SETTING_ON if want else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	for inst in _shadow_casters:
		inst.cast_shadow = mode


func _apply_bands(force: bool) -> void:
	var rs := GraphicsQuality.range_scale()
	var sk := "%.1f|%.2f" % [_planet_km, rs]
	if not force and sk == _band_spec_key:
		return
	_band_spec_key = sk
	_shadow_casters.clear()
	for key in _fmmi:
		_set_band_params(_fmmi[key], String(key), rs, true)
	for key in _mmi:
		_set_band_params(_mmi[key], String(key), rs, false)
	main.region_view.set_scenery_handoffs(handoff(CLASS_TREE, rs), handoff(CLASS_ROCK, rs))


# Between which distances the ground takes a class over from its models.
static func handoff(cls: int, rs: float) -> Vector2:
	var sp := class_spec(cls, rs, true)
	var bands: Array = sp["bands"]
	return Vector2(float(bands[1]), float(bands[2]))   # painted in as the standing ones thin out


func _set_band_params(instance: MultiMeshInstance3D, key: String, rs: float, fine: bool) -> void:
	var cls := class_of(key.get_slice("/", 0))
	var spec := class_spec(cls, rs, fine)
	var bands: Array = spec["bands"]
	var blends: Array = spec["blend"]
	var band := ["LOD0", "LOD1", "CARD"].find(key.get_file())
	# Refresh casters with the distance bands on every preset change.
	# Within the sun cascades' reach (main.gd) the fine trees, rocks and bushes cast; grass is too small to.
	var casts := fine and (band < 2 and cls in [CLASS_TREE, CLASS_ROCK] or band == 0 and key.get_slice("/", 0) in ["cactus", "shrub", "deadwood"])
	if casts:
		_shadow_casters.append(instance)
	instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if (casts and _shadows_low_alt) else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var last: int = int(spec["n"]) - 1
	var near := 0.0 if band == 0 else float(bands[band - 1])
	var near_blend := 0.0 if band == 0 else float(blends[band - 1])
	if not fine and band == 0:
		# Inside the fine tiles' reach the fine instances stand: the coarse ones begin where those end.
		var fs := class_spec(cls, rs, true)
		var edge: int = int(fs["n"]) - 1
		near = float(fs["bands"][edge])
		near_blend = float(fs["blend"][edge])
	instance.set_instance_shader_parameter("foliage_range", true)
	instance.set_instance_shader_parameter("true_range", true)
	instance.set_instance_shader_parameter("grow", FINE_CARD_GROW if (fine and cls == CLASS_TREE and band == 2) else 1.0)
	instance.set_instance_shader_parameter("lod_near", near / _planet_km)
	instance.set_instance_shader_parameter("lod_far", float(bands[band]) / _planet_km)
	instance.set_instance_shader_parameter("foliage_blend", Vector2(near_blend, float(blends[band])) / _planet_km)
	instance.set_instance_shader_parameter("fade_out", (float(spec["fade"]) / _planet_km) if band == last else 0.0)
	# The far tree card thins toward its outer edge.
	var thin := Vector2.ZERO
	if not fine and cls == CLASS_TREE and band == 2 and GraphicsQuality.level() != GraphicsQuality.LOW:
		thin = Vector2(PAINTED_THIN_KM * rs, float(bands[2])) / _planet_km
	instance.set_instance_shader_parameter("thin_range", thin)


# The cube face, and the tile of an `n`-tile face, a direction falls in (the inverse of _cube_dir).
static func _dir_to_tile(dir: Vector3, n: int) -> Vector3i:
	var core := Vector3(dir.x, -dir.z, dir.y)   # _cube_dir turns the core's (x, y, z) into (x, z, -y)
	var ax := absf(core.x)
	var ay := absf(core.y)
	var az := absf(core.z)
	var face := 0
	var a := 0.0
	var b := 0.0
	if ax >= ay and ax >= az:
		face = 0 if core.x > 0.0 else 1
		a = core.y / core.x
		b = core.z / ax
	elif ay >= az:
		face = 2 if core.y > 0.0 else 3
		a = (-core.x / core.y) if core.y > 0.0 else (core.x / ay)
		b = core.z / ay
	else:
		face = 4 if core.z > 0.0 else 5
		a = core.x / az
		b = (core.y / core.z) if core.z > 0.0 else (-core.y / az)
	var u := atan(a) / (PI * 0.25)
	var v := atan(b) / (PI * 0.25)
	return Vector3i(face, clampi(int(floor((u + 1.0) * 0.5 * n)), 0, n - 1), clampi(int(floor((v + 1.0) * 0.5 * n)), 0, n - 1))


static func _fine_centre(key: Vector3i) -> Vector3:
	var step := 2.0 / FINE_TILES
	return _cube_dir(key.x - FINE_BIT, -1.0 + (float(key.y) + 0.5) * step, -1.0 + (float(key.z) + 0.5) * step)


func _fine_tile_km() -> float:
	return _planet_km * 0.785398163 * (2.0 / FINE_TILES)


# Which fine tiles stand around the camera, and which bands of each may draw. The land is drawn
# exaggerated, so a tile's place is where its middle is drawn (surface_points), not its direction on
# the unit sphere. Only a camera near the ground it looks at holds any.
func _scan_fine(cam: Camera3D) -> void:
	var rs := GraphicsQuality.range_scale()
	var specs := []
	var reach := 0.0
	for cls in PAINTED_SPECS.size():
		var sp := class_spec(cls, rs, true)
		specs.append(sp)
		reach = maxf(reach, float(sp["bands"][int(sp["n"]) - 1]) + float(sp["blend"][int(sp["n"]) - 1]))
	var tile_km := _fine_tile_km()
	var tile_reach := tile_km * 0.73
	if main.rig.dist * _planet_km > 4.0 * reach or GroundKind.cells().is_empty():
		if not _fassign.is_empty() or not _fwanted.is_empty():
			_fassign.clear()
			_fwanted.clear()
			_fdirty = true
		return
	var cam_pos: Vector3 = main.rig.eye()
	var home := _dir_to_tile(cam_pos.normalized(), FINE_TILES)
	if home.x != _fsplit.x or absi(home.y - _fsplit.y) >= 2 or absi(home.z - _fsplit.z) >= 2:
		_fsplit = home
		_fdirty = true
	var span := int(ceil((reach + tile_reach) / tile_km))
	var keys: Array[Vector3i] = []
	var dirs := PackedVector3Array()
	for dj in range(-span, span + 1):
		for di in range(-span, span + 1):
			var i := home.y + di
			var j := home.z + dj
			if i < 0 or j < 0 or i >= FINE_TILES or j >= FINE_TILES:
				continue   # across a cube edge: left for the coarse tiles
			var key := Vector3i(FINE_BIT + home.x, i, j)
			keys.append(key)
			dirs.append(_fine_centre(key))
	var where: PackedVector3Array = main.sim.surface_points(Vector3.UP, 0.0, dirs, main.globe.exaggeration_now, true)
	if where.size() != keys.size():
		return
	var planes: Array[Plane] = main.rig.frustum()
	var tile_r := (tile_reach * 1.15) / _planet_km
	var assign := {}
	var want := []
	for n in keys.size():
		var key: Vector3i = keys[n]
		var centre: Vector3 = where[n]
		var d := cam_pos.distance_to(centre) * _planet_km
		if d - tile_reach > reach:
			continue
		if d > 1.0 + tile_reach and planes.size() == 6:   # the ring right round the camera is always held
			var culled := false
			for pl in planes:
				if pl.distance_to(centre) > tile_r:
					culled = true
					break
			if culled:
				continue
		var bands := 0
		for cls in specs.size():
			var sp: Dictionary = specs[cls]
			for band in int(sp["n"]):
				var bn: float = 0.0 if band == 0 else float(sp["bands"][band - 1]) - float(sp["blend"][band - 1])
				var be: float = float(sp["bands"][band]) + float(sp["blend"][band])
				if d + tile_reach >= bn and d - tile_reach <= be:
					bands |= 1 << (band + cls * 3)
		if bands == 0:
			continue
		# Wait for the actual ground before fitting near-camera scenery.
		var mask := _ground_mask(key)
		if mask < 0:
			continue
		assign[key] = bands
		var stale: bool = _ftiles.has(key) and _ftiles[key].ground_mask != mask
		if not _pending.has(key) and (not _ftiles.has(key) or stale):
			want.append([d, key])
	want.sort_custom(func(a, b): return a[0] < b[0])
	_fwanted = want
	if assign != _fassign:
		_fassign = assign
		_fdirty = true
	if _ftiles.size() > FINE_MAX:
		for key in _ftiles.keys():
			if not assign.has(key):
				_ftiles.erase(key)


func _request_fine() -> void:
	if GroundKind.cells().is_empty():
		return
	var n := 0
	while n < FINE_PER_FRAME and _tasks.size() < MAX_SAMPLE_TASKS and not _fwanted.is_empty():
		var w: Array = _fwanted.pop_front()
		var key: Vector3i = w[1]
		if _pending.has(key) or _ftiles.has(key):
			continue
		var ts := Time.get_ticks_usec()
		_sample(key)
		main._prof("scenery_sample_fine", ts)
		n += 1


# The fine tiles in their buffers: partitioned into 4 spatial quadrants around _fsplit so
# Godot frustum-culls out-of-view quadrants automatically even under 6x LOD0 reach.
func _rebuild_fine() -> void:
	var keys := _fassign.keys()
	keys.sort()
	var parts := PackedInt32Array()
	var live := []
	for k in keys:
		if _ftiles.has(k):
			parts.append(_ftiles[k]["id"])
			parts.append(_fassign[k])
			live.append(k)
	var sig := "%d:%d|%d,%d,%d" % [hash(parts), parts.size(), _fsplit.x, _fsplit.y, _fsplit.z]
	if sig == _fsig:
		return
	_fsig = sig
	var bufs := {}
	for k in live:
		var kv: Vector3i = k
		var bucket := (1 if kv.y >= _fsplit.y else 0) | (2 if kv.z >= _fsplit.z else 0)
		var bands: int = _fassign[k]
		var tile: Dictionary = _ftiles[k]
		var tile_bounds: AABB = tile["bounds"]
		var anchor: Vector3 = tile["centre"]
		var t := _tile_for_draw(tile)
		for item in t["items"]:
			var meta: Array = _fitem_meta.get(item, [])
			if meta.is_empty():
				var s_item := String(item)
				meta = [class_of(s_item.get_slice("/", 0)) * 3, s_item + "/LOD0", s_item + "/LOD1", s_item + "/CARD"]
				_fitem_meta[item] = meta
			var shift: int = meta[0]
			var src: PackedFloat32Array = t["items"][item]
			if src.is_empty():
				continue
			for band in 3:
				if (bands & (1 << (band + shift))) == 0:
					continue
				var bkey := _ensure_fine_mmi(meta[band + 1], bucket)
				if bkey.is_empty():
					continue
				if not bufs.has(bkey):
					bufs[bkey] = [[], tile_bounds, PackedVector3Array()]
				else:
					bufs[bkey][1] = (bufs[bkey][1] as AABB).merge(tile_bounds)
				bufs[bkey][0].append(src)
				bufs[bkey][2].append(anchor - _draw_at)
	var total := 0
	for mk in _fmmi:
		var mmi: MultiMeshInstance3D = _fmmi[mk]
		var mm := mmi.multimesh
		if not bufs.has(mk):
			if mm.instance_count != 0:
				mm.instance_count = 0
			mmi.visible = false
			continue
		mmi.position = _draw_at
		var count: int = main.sim.upload_place_multimesh(mm, bufs[mk][0], bufs[mk][2])
		if count > 0:
			var box: AABB = bufs[mk][1]
			box.position -= _draw_at
			mmi.custom_aabb = box.grow(0.002)
		mmi.visible = count > 0
		total += count
	fine_instances = total


static func _cube_dir(face: int, u: float, v: float) -> Vector3:
	var a := tan(u * (PI * 0.25))
	var b := tan(v * (PI * 0.25))
	var p := Vector3.ZERO
	match face:
		0: p = Vector3(1.0, a, b)
		1: p = Vector3(-1.0, -a, b)
		2: p = Vector3(-a, 1.0, b)
		3: p = Vector3(a, -1.0, b)
		4: p = Vector3(a, b, 1.0)
		_: p = Vector3(a, -b, -1.0)
	var core := p.normalized()
	return Vector3(core.x, core.z, -core.y)


static func _tile_centre(key: Vector3i) -> Vector3:
	var u := -1.0 + (float(key.y) + 0.5) * (2.0 / 512.0)
	var v := -1.0 + (float(key.z) + 0.5) * (2.0 / 512.0)
	return _cube_dir(key.x, u, v)


# Which tiles are wanted, and at which band: enumerate the 8x8 sub-tiles inside
# active L6 quadtree tiles within reach that the camera can see.
func _scan(cam: Camera3D) -> void:
	_scan_begin(cam)
	while _sc_on:
		_scan_step(false)


func _scan_begin(cam: Camera3D) -> void:
	_sc_on = false
	var rv: RegionView = main.region_view
	var rs := GraphicsQuality.range_scale()
	var specs := []
	var max_far := 0.0
	for cls in PAINTED_SPECS.size():
		var sp := class_spec(cls, rs)
		specs.append(sp)
		max_far = maxf(max_far, float(sp["bands"][int(sp["n"]) - 1]) + float(sp["blend"][int(sp["n"]) - 1]))
	max_far += TILE_REACH
	var cam_pos: Vector3 = main.rig.eye()
	var cam_alt_km := (cam_pos.length() - 1.0) * _planet_km
	if cam_alt_km > max_far + TILE_KM or rv == null or rv._l6_active.is_empty():
		if not _assign.is_empty() or not _wanted.is_empty():
			_assign.clear()
			_wanted.clear()
			_dirty = true
		return
	var l6_list: Array = []
	for l6 in rv._l6_active.keys():
		var l6k: Vector3i = l6
		if int(main.sim.tile_terrain_state(l6k.x, 6, l6k.y, l6k.z)) != 0:
			l6_list.append(l6k)
	var planes: Array[Plane] = main.rig.frustum()
	var has_frustum := planes.size() == 6
	var tile_r := (TILE_REACH * 1.15) / _planet_km
	var vp := Vector2.ZERO if has_frustum else get_viewport().get_visible_rect().size
	_sc = {"cam": cam, "specs": specs, "max_far": max_far, "cam_pos": cam_pos, "l6_list": l6_list, "idx": 0,
		"planes": planes, "has_frustum": has_frustum, "tile_r": tile_r, "vp": vp, "assign": {}, "want": []}
	_sc_on = true


func _scan_step(sliced: bool) -> void:
	var t0 := Time.get_ticks_usec()
	var cam: Camera3D = _sc["cam"]
	var specs: Array = _sc["specs"]
	var max_far: float = _sc["max_far"]
	var cam_pos: Vector3 = _sc["cam_pos"]
	var l6_list: Array = _sc["l6_list"]
	var planes: Array[Plane] = _sc["planes"]
	var has_frustum: bool = _sc["has_frustum"]
	var tile_r: float = _sc["tile_r"]
	var vp: Vector2 = _sc["vp"]
	var assign: Dictionary = _sc["assign"]
	var want: Array = _sc["want"]
	var i: int = int(_sc["idx"])
	while i < l6_list.size():
		if sliced and Time.get_ticks_usec() - t0 > SCAN_SLICE_US:
			_sc["idx"] = i
			return
		var l6k: Vector3i = l6_list[i]
		i += 1
		var sub_keys: Array[Vector3i] = []
		var sub_dirs := PackedVector3Array()
		sub_keys.resize(64)
		sub_dirs.resize(64)
		var si := 0
		for sy in 8:
			for sx in 8:
				var skey := Vector3i(l6k.x, l6k.y * 8 + sx, l6k.z * 8 + sy)
				sub_keys[si] = skey
				sub_dirs[si] = _tile_centre(skey)
				si += 1
		var sub_where: PackedVector3Array = main.sim.surface_points(Vector3.UP, 0.0, sub_dirs, main.globe.exaggeration_now, true)
		var use_surf := sub_where.size() == 64
		for idx in 64:
				var key: Vector3i = sub_keys[idx]
				var centre: Vector3 = sub_where[idx] if use_surf else sub_dirs[idx]
				var d := cam_pos.distance_to(centre) * _planet_km
				if d > max_far:
					continue
				if has_frustum:
					var culled := false
					for pl in planes:
						if pl.distance_to(centre) > tile_r:
							culled = true
							break
					if culled:
						continue
				elif d > TILE_KM * 2.5:
					if main.rig.behind(centre):
						continue
					var s: Vector2 = main.rig.screen_point(centre)
					var margin := vp * 0.45
					if s.x < -margin.x or s.y < -margin.y or s.x > vp.x + margin.x or s.y > vp.y + margin.y:
						continue
				var bands := 0
				for cls in specs.size():
					var sp: Dictionary = specs[cls]
					for band in int(sp["n"]):
						var bn: float = 0.0 if band == 0 else float(sp["bands"][band - 1]) - float(sp["blend"][band - 1])
						var be: float = float(sp["bands"][band]) + float(sp["blend"][band])
						if d + TILE_REACH >= bn and d - TILE_REACH <= be:
							bands |= 1 << (band + cls * 3)
				if bands == 0:
					continue
				if d - TILE_REACH >= FAR_TILE_FRAC * (float(specs[0]["bands"][2]) + float(specs[0]["blend"][2])):
					bands |= FAR_TILE
				assign[key] = bands
				var gmask := _ground_mask(key)
				var stale: bool = _tiles.has(key) and gmask >= 0 and _tiles[key].ground_mask != gmask
				if not _pending.has(key) and (not _tiles.has(key) or stale):
					want.append([d, key])
	want.sort_custom(func(a, b): return a[0] < b[0])
	_wanted = want
	_sc_on = false
	_sc = {}
	# Forget tiles well out of sight once many are held (they are sampled again if wanted).
	if _tiles.size() > MAX_TILES:
		for key in _tiles.keys():
			if not assign.has(key) and cam_pos.distance_to(_tiles[key]["centre"]) * _planet_km > max_far * 1.25:
				_tiles.erase(key)
	if assign != _assign:
		# A change among the far tiles only is committed at most every FAR_COMMIT_MS: each commit
		# re-uploads whole card buffers, and out there nothing depends on it at once.
		var near_change := false
		for k in assign:
			var was: int = _assign.get(k, 0)
			if assign[k] != was and ((assign[k] & FAR_TILE) == 0 or (was & FAR_TILE) == 0):
				near_change = true
				break
		if not near_change:
			for k in _assign:
				if not assign.has(k) and (int(_assign[k]) & FAR_TILE) == 0:
					near_change = true
					break
		var now := Time.get_ticks_msec()
		if near_change or now - _far_commit_ms >= FAR_COMMIT_MS:
			if not near_change:
				_far_commit_ms = now
			_assign = assign
			_dirty = true


func _request() -> void:
	if GroundKind.cells().is_empty():
		return   # tiles are placed by the kinds of ground: wait until they are known
	var n := 0
	while n < TILES_PER_FRAME and _tasks.size() < MAX_SAMPLE_TASKS and not _wanted.is_empty():
		var w: Array = _wanted.pop_front()
		var key: Vector3i = w[1]
		if _pending.has(key) or _tiles.has(key):
			continue
		var ts := Time.get_ticks_usec()
		_sample(key)
		main._prof("scenery_sample", ts)
		n += 1


# Both grids subdivide level 6 exactly. Only the outer strip of a terrain
# tile can change when a neighbour switches detail.
func _ground_mask(key: Vector3i) -> int:
	var fine := key.x >= FINE_BIT
	return main.region_view.ground_stamp(key.x - FINE_BIT if fine else key.x, 14 if fine else 9, key.y, key.z)


# Every LOD uses these same samples. Both terrain sampling and placement run on the worker.
func _sample(key: Vector3i) -> void:
	var fine := key.x >= FINE_BIT
	var face := key.x - FINE_BIT if fine else key.x
	var tile_n := FINE_TILES if fine else 512
	var steps := FINE_STEPS if fine else int(round(TILE_KM / SPACING_KM))
	var spacing := _fine_tile_km() / float(steps) if fine else SPACING_KM
	_pending[key] = true
	var job := {"key": key, "face": face, "ground_mask": _ground_mask(key), "steps": steps, "spacing": spacing,
		"biomes": _biomes, "planet_km": _planet_km,
		"patch_km": 0.0, "center": Vector3.UP, "sim": main.sim, "centre": _fine_centre(key) if fine else _tile_centre(key), "lot": _lot,
		"fine": fine, "tile_n": tile_n,
		"rich_cover": fine and _high_foliage(),
		"ground": _ground_cells(), "wetness": GroundKind.wetness(), "variants": _variants_map(),
		"cover_scale": 0.5 if GraphicsQuality.level() == GraphicsQuality.LOW else 1.0,
		"sea_m": float(main.state.get("params", {}).get("ocean_level_m", 0.0)),
		"exaggeration": main.globe.exaggeration_now, "otherworld": _otherworld, "wonders": main.wonders.maps}
	_tasks.append(WorkerThreadPool.add_task(_place.bind(job), false, "scenery tile"))


# GroundKind's cell kinds for the worker (its statics are called here, on the main thread).
static func _ground_cells() -> PackedByteArray:
	return GroundKind.cells()


# The variants each landscape family has, for the worker.
static func _variants_map() -> Dictionary:
	if _variants_cache.is_empty():
		for fam in SceneryAssets.LANDSCAPE_FAMILIES + ["boulders"]:
			_variants_cache[fam] = SceneryAssets.variants(fam)
	return _variants_cache


static func _hash3(a: int, b: int, c: int) -> float:
	var h := (a * 73856093) ^ (b * 19349663) ^ (c * 83492791)
	h = (h ^ (h >> 13)) * 1274126177
	h = h ^ (h >> 16)
	return float(h & 0xFFFF) / 65535.0


static func _biome(biomes: PackedByteArray, cell: int) -> int:
	var at := cell * 8
	if cell < 0 or at + 2 > biomes.size():
		return -1
	return int(round(biomes.decode_half(at)))


# Low-frequency value noise (0..1) over the patch's flat km: the dry and lush land, the young and old
# stands, the clearings. Deterministic from the position alone.
static func _vnoise(x: float, y: float, cell_km: float, salt: int) -> float:
	var fx := x / cell_km
	var fy := y / cell_km
	var ix := int(floor(fx))
	var iy := int(floor(fy))
	var tx := fx - float(ix)
	var ty := fy - float(iy)
	tx = tx * tx * (3.0 - 2.0 * tx)
	ty = ty * ty * (3.0 - 2.0 * ty)
	return lerpf(lerpf(_hash3(ix, iy, salt), _hash3(ix + 1, iy, salt), tx),
		lerpf(_hash3(ix, iy + 1, salt), _hash3(ix + 1, iy + 1, salt), tx), ty)


# Where in its biome's mix of trees (PLANTS, in order) the stand here lies, 0..1, and how tall it grew.
static func kind_of_stand(px: float, py: float) -> float:
	return smoothstep(0.16, 0.84, _vnoise(px, py, STAND_KM, 137))


static func growth_of_stand(px: float, py: float) -> float:
	return lerpf(0.78, 1.22, smoothstep(0.1, 0.9, _vnoise(px, py, STAND_KM * 0.7, 139)))


# A tree's own place in the mix: near its stand's, or anywhere for a stray. q and stray are its hashes, 0..1.
static func in_stand(kind: float, q: float, stray: float) -> float:
	return q if stray < STAND_STRAYS else clampf(kind + 0.3 * (q - 0.5), 0.0, 1.0)


# A hash for a sample of a tile and a purpose (a salt), 0..1.
static func _hs(key: Vector3i, gx: int, gy: int, salt: int) -> float:
	var tx := key.x * 65537 + key.y
	return _hash3(tx * 1031 + gx * 7 + salt * 3, key.z * 1049 + gy * 11 + salt * 5, salt)


# The variant a family places: `want` when the family has it, else one of the family's own by `r`.
# Empty when the family is missing (its meshes are skipped, not an error).
static func _variant(vmap: Dictionary, fam: String, want: String, r: float) -> String:
	var list: Array = vmap.get(fam, [])
	if list.is_empty():
		return ""
	if list.has(want):
		return want
	return String(list[mini(int(r * list.size()), list.size() - 1)])


# Ground cover for a place: [family, variant, scale low, scale high, flags] or empty. The weights
# come from real fields (biome, ground kind, height, shore, the dry-lush and glade fields), never chance alone.
static func _cover_pick(c: Dictionary, vmap: Dictionary, r: float, r2: float) -> Array:
	var biome: int = c["biome"]
	var gk: int = c["gk"]
	var lush: float = c["lush"]
	var glade: float = c["glade"]
	var forest: bool = biome in [4, 8, 9, 13, 14]
	var desert: bool = biome in [5, 6, 10]
	var cold: bool = biome in [2, 3, 4] or float(c["h"]) > 2300.0 or biome == 5
	var sandy: bool = gk == GroundKind.SAND or gk == GroundKind.SANDSTONE or gk == GroundKind.SHINGLE
	var peaty: bool = gk == GroundKind.PEAT
	var w: Array = []
	if desert:
		if biome == 10:
			w.append(["cactus", "column" if r2 < 0.35 else ("prickly" if r2 < 0.8 else "barrel"), 1.0])
		elif biome == 6:
			w.append(["cactus", "prickly" if r2 < 0.6 else "barrel", 0.10])
		w.append(["grass", "dry", 0.7])
		w.append(["shrub", "bare", 0.35 if biome == 10 else 0.9])
	elif cold:
		w.append(["shrub", "bare", 1.0])
		w.append(["shrub", "heather", 0.7 if biome in [3, 4] else 0.2])
		w.append(["grass", "tuft", 0.5])
	else:
		w.append(["grass", "tuft", 1.0])
		w.append(["grass", "meadow", 1.4 * smoothstep(0.45, 0.8, lush)])
		w.append(["grass", "dry", 1.1 * (1.0 - smoothstep(0.2, 0.5, lush)) + (0.8 if sandy else 0.0)])
		if biome in [7, 8, 9, 12, 13]:
			var patch: float = c["patch"]
			w.append(["flowers", "lupin" if patch < 0.34 else ("meadow" if patch < 0.7 else "red"),
				1.6 * smoothstep(0.55, 0.7, patch) * (0.4 + lush)])
		if biome in [7, 8, 11, 12, 13]:
			w.append(["shrub", "flowering", 0.35])
		if biome in [3, 4, 11] or peaty:
			w.append(["shrub", "heather", 0.6])
		if forest and bool(c["tree"]):
			w.append(["deadwood", "trunk", 0.22])
		if forest and glade > 0.7:
			w.append(["deadwood", "stump", 0.14])
	if bool(c["shore"]) and not cold:
		w.append(["deadwood", "driftwood", 1.4 if (gk == GroundKind.SHINGLE or gk == GroundKind.SAND) else 0.3])
	if peaty or gk == GroundKind.SALT:
		w.append(["reeds", "cattail" if peaty else "rushes", 1.2 if peaty else 0.4])
	elif gk == GroundKind.ALLUVIUM and lush > 0.45:
		w.append(["reeds", "reeds", 0.5])
	var total := 0.0
	var ok: Array = []
	for e in w:
		var wt: float = e[2]
		if wt <= 0.0:
			continue
		if not (vmap.get(e[0], []) as Array).has(e[1]):
			continue   # the family or this variant is not in the game yet
		total += wt
		ok.append([e[0], e[1], wt])
	if ok.is_empty():
		return []
	var pick := r * total
	for e in ok:
		pick -= float(e[2])
		if pick <= 0.0 or e == ok[-1]:
			var fam: String = e[0]
			var sc: Array = COVER_SCALE.get(fam, [0.8, 1.3])
			var cflags := 0 if fam == "deadwood" and e[1] == "driftwood" else (SWAY | CLEARABLE)
			if e[1] == "lupin" or e[1] == "heather":
				cflags |= PURPLE
			return [fam, e[1], sc[0], sc[1], cflags]
	return []


# On a worker: samples terrain and places every tree, stone and bit of ground cover of a tile.
func _place(job: Dictionary) -> void:
	var key: Vector3i = job["key"]
	var face: int = job["face"]
	var steps: int = job["steps"]
	var tile_n: float = float(job["tile_n"])
	var sim_ref: SimCore = job["sim"]
	var dirs := PackedVector3Array()
	dirs.resize(steps * steps)
	var u0 := -1.0 + float(key.y) * (2.0 / tile_n)
	var v0 := -1.0 + float(key.z) * (2.0 / tile_n)
	var du := (2.0 / tile_n) / float(steps)
	var dv := (2.0 / tile_n) / float(steps)
	var ktx := key.x * 131071 + key.y
	var ktx2 := key.x * 65537 + key.y
	var di := 0
	for gy in steps:
		for gx in steps:
			var h := _hash3(ktx * 977 + gx, key.z * 613 + gy, 11)
			var h2 := _hash3(ktx2 * 389 + gx, key.z * 211 + gy, 29)
			dirs[di] = _cube_dir(face, u0 + (gx + 0.15 + 0.7 * h) * du, v0 + (gy + 0.15 + 0.7 * h2) * dv)
			di += 1
	var samples: Array = sim_ref.land_samples(Vector3.UP, 0.0, dirs, float(job["exaggeration"]))
	var ms: Dictionary = sim_ref.map_samples(dirs, false)
	var pts: PackedVector3Array = samples[0]
	var height: PackedFloat32Array = samples[1]
	var cells: PackedInt32Array = ms.get("cells", PackedInt32Array())
	var biomes: PackedByteArray = job["biomes"]
	var ground: PackedByteArray = job["ground"]
	var wetness: PackedByteArray = job["wetness"]
	var vmap: Dictionary = job["variants"]
	var planet_km: float = job["planet_km"]
	var ow: Dictionary = job["otherworld"]
	var unit := SceneryAssets.KM_PER_M / planet_km
	var items := {}
	var n := pts.size()
	if cells.size() != n:
		_finish(job, items)
		return
	var spacing: float = job["spacing"]
	var fine: bool = job["fine"]
	var sea_m: float = job["sea_m"]
	var wet := PackedByteArray()
	wet.resize(n)
	for k in n:
		height[k] -= sea_m
		wet[k] = 1 if height[k] < DRY_MIN_M else 0
	var tries := 4 if fine else 2
	var p_tree := spacing * spacing / float(tries)
	var km_scale := planet_km * 0.785398163
	var u_tile := -1.0 + float(key.y) * (2.0 / tile_n)
	var v_tile := -1.0 + float(key.z) * (2.0 / tile_n)
	# Fine tiles vary on the scale of stands and clearings (hundreds of metres), coarse ones on regions.
	var cell_lush := 2.5 if fine else 70.0
	var cell_age := 1.0 if fine else 38.0
	var cell_glade := 0.45 if fine else 9.0
	var tree_scale := (0.6 if GraphicsQuality.level() == GraphicsQuality.LOW else 1.0) if fine else 1.0
	var hkey_x := key.x * 65537 + key.y
	var wonders := WondersView.near(job["wonders"], job["centre"], spacing * steps / planet_km)
	for idx in n:
		var cell: int = cells[idx]
		if cell < 0:
			continue
		var h: float = height[idx]
		if h < 4.0 or wet[idx] == 1:
			continue
		var gx := idx % steps
		var gy := idx / steps
		var hx: float = height[idx + 1] if gx + 1 < steps else height[idx - 1]
		var hy: float = height[idx + steps] if gy + 1 < steps else height[idx - steps]
		var slope := maxf(absf(hx - h), absf(hy - h)) / spacing
		var biome := _biome(biomes, cell)
		var r1 := _hash3(hkey_x * 131 + gx, key.z * 151 + gy, 3)
		var r2 := _hash3(hkey_x * 71 + gx, key.z * 97 + gy, 7)
		var r3 := _hash3(hkey_x * 53 + gx, key.z * 37 + gy, 13)
		var at: Vector3 = pts[idx]
		var up := at.normalized()
		# A legendary biome's own growths among its neighbours' at the edge, and alone where it holds the ground.
		var glassy := false
		if not wonders.is_empty():
			var held := WondersView.at(wonders, up)
			if int(held.x) == WondersView.MIRROR_BASIN:
				held.y = smoothstep(0.08, 0.30, held.y)      # where wonders.gdshaderinc lays the salt, no plant stands in it
			if held.x >= 0.0 and _hash3(hkey_x * 113 + gx, key.z * 127 + gy, 83) < held.y:
				if int(held.x) == WondersView.GLASSWOOD:
					biome = WondersView.GLASS_ROW
					glassy = true
				elif int(held.x) == WondersView.MIRROR_BASIN and slope < 45.0:
					_salt(items, at, unit, cell, slope, held.y, r1, r2, r3, fine)
					continue
		var side := up.cross(Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT).normalized()
		var px := (u_tile + (float(gx) + 0.5) * (2.0 / tile_n / float(steps))) * km_scale
		var py := (v_tile + (float(gy) + 0.5) * (2.0 / tile_n / float(steps))) * km_scale
		var lush := _vnoise(px, py, cell_lush, 101)
		if cell >= 0 and cell < wetness.size() and wetness[cell] != 128:
			lush = 0.7 * float(wetness[cell]) / 255.0 + 0.3 * lush
		var stand_age := _vnoise(px, py, cell_age, 103)
		var glade := _vnoise(px, py, cell_glade, 107)
		# A wood is made of stands: its kinds keep company, and one stand grew taller than the next, so it is not
		# one mixture from end to end. Every tile asks the same field, so the near and the far trees agree.
		var stand_kind := kind_of_stand(px, py)
		var stand_grow := growth_of_stand(px, py)
		var gk: int = ground[cell] if cell >= 0 and cell < ground.size() else GroundKind.LOAM
		var interior := gx > 0 and gy > 0 and gx + 1 < steps and gy + 1 < steps
		var dry_all := interior and wet[idx - 1] == 0 and wet[idx + 1] == 0 and wet[idx - steps] == 0 and wet[idx + steps] == 0
		# A forest runs on across the edges of its tiles: an edge sample asks the neighbours it has.
		var dry_here := dry_all or (fine and not interior and biome in FOREST_BIOMES
			and (gx == 0 or wet[idx - 1] == 0) and (gx + 1 == steps or wet[idx + 1] == 0)
			and (gy == 0 or wet[idx - steps] == 0) and (gy + 1 == steps or wet[idx + steps] == 0))
		var shore := h < 10.0 or (interior and not dry_all)
		var near: Array = sim_ref.river_nearest(at)
		var rc: float = float(near[0])
		var placed := false
		if PLANTS.has(biome) and slope < 320.0:
			var spec: Array = PLANTS[biome]
			var density: float = spec[0]
			# Fine tiles stand at the biome's real stand density; the riparian and shore thickening scales with it.
			var dscale := (float(FINE_DENSITY.get(biome, density)) * tree_scale / maxf(density, 1e-4)) if fine else 1.0
			density *= dscale
			if job["rich_cover"] and biome in [5, 6, 10]:
				density *= 3.5
			if fine:
				density *= lerpf(0.55, 1.4, _vnoise(px, py, 0.12, 113)) * lerpf(0.7, 1.3, _vnoise(px, py, 0.8, 127)) * (1.0 - 0.85 * smoothstep(0.76, 0.9, glade))
				if biome in [7, 11, 12]:   # in open country trees keep company: groves, and wide grass between
					density *= lerpf(0.35 if biome == 11 else 0.12, 4.2, smoothstep(0.48, 0.80, _vnoise(px, py, 0.26, 131)))
			else:
				density *= lerpf(0.82, 1.14, lush) * (1.0 - 0.6 * smoothstep(0.76, 0.9, glade))
			if rc < 5.0 and biome in [4, 7, 8, 9, 11]:
				density = maxf(density, (1.0 - smoothstep(1.0, 5.0, rc)) * (0.6 + 0.55 * lush) * dscale)
			if shore and biome in [10, 11, 12, 13, 14]:
				density = maxf(density, 0.48 * dscale * (1.0 - smoothstep(20.0, 105.0, slope)))
			if job["rich_cover"] and biome in [13, 14]:
				density *= 1.42
			density *= (1.0 - smoothstep(180.0, 320.0, slope)) * (1.0 - smoothstep(2300.0, 3300.0, h))
			for t in tries:
				var salt := (t - 1) * 3
				var q1 := r1 if t == 0 else _hash3(hkey_x * 59 + gx, key.z * 83 + gy, 17 + salt)
				if q1 >= density * p_tree:
					continue
				var q2 := r2 if t == 0 else _hash3(hkey_x * 31 + gx, key.z * 43 + gy, 19 + salt)
				var q3 := r3 if t == 0 else _hash3(hkey_x * 17 + gx, key.z * 23 + gy, 23 + salt)
				var where := at
				if t == 1 or (job["rich_cover"] and biome in FOREST_BIOMES and t > 1):
					var off := side.rotated(up, q3 * TAU) * (spacing * 0.45 / planet_km) * at.length()
					where = at + off
					if not dry_here:
						continue
				if rc < 1.5 and sim_ref.river_clearance(where) < TREE_RIVER_KM:
					continue
				var weights: Array = []
				var total := 0.0
				for e in spec[1]:
					var wt := float(e[2])
					if e[1] == "young":
						wt *= lerpf(1.7, 0.45, stand_age)
					elif e[1] == "old":
						wt *= lerpf(0.4, 1.9, stand_age)
					weights.append(wt)
					total += wt
				var pick := (in_stand(stand_kind, q2, q3) if biome in FOREST_BIOMES else q2) * total
				for ei in spec[1].size():
					var e: Array = spec[1][ei]
					pick -= float(weights[ei])
					if pick <= 0.0 or ei == spec[1].size() - 1:
						var fam: String = e[0]
						var variant: String = e[1]
						if job["rich_cover"] and biome in [6, 10] and q3 < 0.42:
							fam = "tree_scrub"
							variant = "old"
						if fam == "tree_conifer" and variant == "mature" and q3 < 0.72 and slope < 145.0:
							fam = "tree_copse"
							variant = "spruce"
						elif job["rich_cover"] and biome in [13, 14] and rc < 0.042 and q2 < 0.36:
							fam = "tree_palm"
							variant = "old" if q3 > 0.6 else "mature"
						elif shore and biome in [10, 11, 12, 13, 14] and q3 < 0.68:
							fam = "tree_palm"
							variant = "mature"
						var flags := SWAY | CLEARABLE
						# Keep occasional trees along the water when fields clear the floodplain.
						if job["rich_cover"] and rc < 0.043 and q3 < 0.38 and fam == "tree_broadleaf":
							flags = SWAY
						if fam == "tree_broadleaf" and biome in DECIDUOUS_BIOMES:
							flags |= DECIDUOUS
						var sp := species_of(fam, biome, rc, _hash3(hkey_x * 71 + gx, key.z * 97 + gy, 31 + t), ow,
							_hash3(hkey_x * 29 + gx, key.z * 61 + gy, 71 + t))
						if sp > 0:
							flags |= sp << SPECIES_SHIFT
							if sp <= 2 and biome in DECIDUOUS_BIOMES:
								flags |= DECIDUOUS
							elif sp > 5:
								flags &= ~DECIDUOUS
						var grow := lerpf(1.1, 1.7, q3) * stand_grow if (fine and biome in FOREST_BIOMES) else lerpf(0.76, 1.0, q3)
						_add(items, "%s/%s" % [fam, variant], where, unit * grow, q3 * TAU, cell, biome, q1 / maxf(density * p_tree, 1e-4), flags)
						placed = true
						break
		var tree_here := placed
		if glassy and not placed and fine and r2 < 0.30:      # what the old trees dropped
			_add(items, "boulders/" + ROCKS[int(r3 * 2.999)], at, unit * lerpf(0.7, 1.35, r1), r1 * TAU, cell, biome, r3,
				(27 + mini(int(r2 * 10.0), 2)) << SPECIES_SHIFT, 0.05)
			placed = true
		if not placed and (rc >= STONE_RIVER_KM):
			var dry := 1.0 if biome in [5, 6, 10] else 0.0
			var p_b := 0.012 + 0.16 * smoothstep(120.0, 420.0, slope) + 0.06 * smoothstep(1500.0, 3000.0, h) + 0.035 * dry
			var odd_rock := odd_rock_of(ow, biome, _hash3(hkey_x * 43 + gx, key.z * 47 + gy, 73), _hash3(hkey_x * 67 + gx, key.z * 19 + gy, 79)) << SPECIES_SHIFT
			if r2 < p_b:
				_add(items, "boulders/" + ROCKS[int(r3 * 2.999)], at, unit * minf(1.0, lerpf(0.7, 1.7, r1)), r1 * TAU, cell, biome, r3, (BUFF_PALE if biome in [6, 10] else 0) | odd_rock, 0.3)
			else:
				var rocky := gk == GroundKind.GRANITE or gk == GroundKind.SANDSTONE or gk == GroundKind.LIMESTONE
				var p_out := (0.006 + 0.035 * smoothstep(50.0, 200.0, slope)) * (1.4 if biome in [4, 8, 9, 13] else 1.0) if rocky else 0.0
				var p_bas := (0.05 + 0.05 * smoothstep(100.0, 300.0, slope)) if gk == GroundKind.BASALT else 0.0
				var p_ari := (0.028 if biome in [5, 6, 10] else 0.0) + (0.012 if gk == GroundKind.SANDSTONE else 0.0)
				var p_coa := (0.05 + 0.07 * smoothstep(40.0, 150.0, slope)) if (shore and h < 40.0) else 0.0
				var p_scr := 0.10 * smoothstep(150.0, 350.0, slope) * smoothstep(300.0, 900.0, h) + (0.05 if gk == GroundKind.MORAINE else 0.0)
				var u := r2 - p_b
				var fam := ""
				var want := ""
				var lo := 1.0
				var hi := 1.8
				if u < p_out:
					fam = "outcrop"
					want = "tor" if gk == GroundKind.GRANITE else "ledge"
					if slope > 240.0:
						want = "crag"
					lo = 1.1
					hi = 2.3
				elif (u - p_out) < p_bas:
					fam = "basalt"
					want = "columns" if r3 < 0.4 else ("flow" if r3 < 0.72 else "cone")
				elif (u - p_out - p_bas) < p_ari:
					fam = "arid_rock"
					want = "mesa" if r3 < 0.22 else ("butte" if r3 < 0.42 else ("stepped" if r3 < 0.62 else ("hoodoo" if r3 < 0.84 else "arch")))
					lo = 1.5
					hi = 3.0
				elif (u - p_out - p_bas - p_ari) < p_coa:
					fam = "coast_rock"
					want = "stack" if slope > 150.0 else ("shelf" if r3 < 0.5 else "skerry")
				elif (u - p_out - p_bas - p_ari - p_coa) < p_scr:
					fam = "scree"
					want = "talus" if slope > 200.0 else ("erratic" if (gk == GroundKind.MORAINE and r3 < 0.35) else "gravel")
					lo = 0.7
					hi = 1.5
				var variant := _variant(vmap, fam, want, r3) if fam != "" else ""
				if variant != "":
					var warm := 0
					if fam == "arid_rock" or (fam == "outcrop" and gk == GroundKind.SANDSTONE):
						warm = BUFF_RED if (gk == GroundKind.SANDSTONE or gk == GroundKind.SAND) else BUFF_PALE
					_add(items, "%s/%s" % [fam, variant], at, unit * minf(1.0, lerpf(lo, hi, r1)), r1 * TAU, cell, biome, r3, warm | odd_rock, 0.3)
		var pf: float = COVER_BIOME.get(biome, 0.0)
		if pf > 0.0 and slope < 340.0 and h < 3400.0:
			pf *= float(job["cover_scale"]) * 1.5 * (0.55 + 0.9 * lush) * (1.0 - smoothstep(160.0, 340.0, slope)) * (1.0 + 0.7 * smoothstep(0.62, 0.8, glade))
			pf *= (1.25 if tree_here else 1.0) * (1.0 - smoothstep(2400.0, 3400.0, h))
			# Clumps with bare ground between them in arid districts, more
			# low growth beneath a wet forest canopy.
			var cover_size := 1.0
			if job["rich_cover"]:
				var patch := _vnoise(px, py, 0.041, 241)
				if biome in [5, 6, 10]:
					pf *= lerpf(0.25, 8.0, smoothstep(0.41, 0.75, patch))
					cover_size = 1.85
				elif biome in FOREST_BIOMES:
					pf *= lerpf(0.55, 1.8, patch)
					cover_size = 1.75 if biome in [13, 14] else 1.32
			var ctx := {}
			for c in ((COVER_FINE_PER_SAMPLE if fine else COVER_PER_SAMPLE) if dry_all else 1):
				if _hs(key, gx, gy, 41 + c * 7) >= pf:
					continue
				var where := at
				if c > 0:
					where = at + side.rotated(up, _hs(key, gx, gy, 43 + c * 7) * TAU) * (spacing * 0.5 * _hs(key, gx, gy, 45 + c * 7) / planet_km) * at.length()
				if c > 0 and rc < 1.5 and sim_ref.river_clearance(where) < 0.05:
					continue
				if job["rich_cover"] and biome in [13, 14] and c < 5 and rc > 0.024:
					# A lower layer of spreading shrubs occupies the gaps beneath palms.
					var seed := _hs(key, gx, gy, 311 + c)
					_add(items, "tree_scrub/mature", where, unit * lerpf(1.65, 3.1, seed),
						TAU * seed, cell, biome, seed, SWAY | CLEARABLE)
					continue
				if ctx.is_empty():
					ctx = {"biome": biome, "gk": gk, "h": h, "lush": lush, "glade": glade, "shore": shore, "tree": tree_here,
						"patch": _vnoise(px, py, 5.0, 109)}
				var pickc := _cover_pick(ctx, vmap, _hs(key, gx, gy, 47 + c * 7), _hs(key, gx, gy, 49 + c * 7))
				if pickc.is_empty():
					continue
				var yaw := _hs(key, gx, gy, 51 + c * 7) * TAU
				_add(items, "%s/%s" % [pickc[0], pickc[1]], where, unit * minf(cover_size, lerpf(float(pickc[2]), float(pickc[3]), _hs(key, gx, gy, 53 + c * 7))),
					yaw, cell, biome, _hs(key, gx, gy, 55 + c * 7), int(pickc[4]), 0.08)
		if rc < (0.7 if fine else 1.4) and (not (vmap.get("bank_stones", []) as Array).is_empty() or not (vmap.get("reeds", []) as Array).is_empty()):
			var middle: Vector3 = near[2]
			var away: Vector3 = near[1]
			var half: float = float(near[3])
			var tangent := away.cross(up).normalized()
			if tangent.length_squared() < 1e-8:
				tangent = side
			var wetbank: bool = lush > 0.4 or gk == GroundKind.ALLUVIUM or gk == GroundKind.PEAT
			# Stones and reeds crowd the water's edge of a narrow stream and spread over a wider
			# band beside a big river.
			var bank_near := minf(BANK_NEAR_KM, 0.006 + 0.1 * half)
			var bank_far := minf(BANK_FAR_KM, 0.07 + 0.9 * half)
			# Scours leave stretches of bare bank between bars of stones.
			# The long axis of each group follows the local river tangent.
			if job["rich_cover"] and rc >= 0.0 and rc < 0.032:
				var bar := smoothstep(0.25, 0.66, _vnoise(px, py, 0.047, 359))
				var yaw := atan2(tangent.dot(up.cross(-side)), tangent.dot(-side))
				for b in int(8 * bar):
					var salt := 373 + 5 * b
					var sd := _hs(key, gx, gy, salt)
					var off := 0.0005 + 0.005 * sd * sd
					var along := (_hs(key, gx, gy, salt + 1) - 0.5) * spacing
					var root := (middle + (away * (half + off) + tangent * along) / planet_km).normalized()
					var cl: float = sim_ref.river_clearance(root)
					if cl < 0.0 or cl > 0.006:
						continue
					var size := _hs(key, gx, gy, salt + 2)
					var stone := "pebbles" if size < 0.25 else ("cobbles" if size < 0.72 else "boulders")
					if stone not in vmap.get("bank_stones", []):
						continue
					var scale_m := lerpf(0.91, 2.08, _hs(key, gx, gy, salt + 3))
					_add(items, "bank_stones/" + stone, root * at.length(), unit * scale_m,
						yaw + 0.9 * (_hs(key, gx, gy, salt + 4) - 0.5), cell, biome, sd, 0, 0.3)
			# The gallery wood: where the water keeps the ground damp, trees crowd the bank in groves
			# with bushes under them, and the fields stop short of it.
			if fine and rc >= 0.0 and rc < GALLERY_KM + 0.03 and slope < 200.0 and biome in GALLERY_BIOMES:
				var grove := smoothstep(0.26, 0.60, _vnoise(px, py, 0.16, 401))
				for b in GALLERY_PER_SAMPLE:
					var salt := 409 + 6 * b
					var sd := _hs(key, gx, gy, salt)
					var where := at + side.rotated(up, _hs(key, gx, gy, salt + 1) * TAU) * (spacing * 0.6 * sqrt(sd) / planet_km) * at.length()
					var cl: float = sim_ref.river_clearance(where)
					var tree := b < 3
					if cl < (TREE_RIVER_KM if tree else 0.003) or cl > GALLERY_KM:
						continue
					var draw := _hs(key, gx, gy, salt + 2)
					if draw >= grove * (1.0 - 0.75 * smoothstep(0.35, 1.0, cl / GALLERY_KM)) * tree_scale:
						continue
					var turn := _hs(key, gx, gy, salt + 3)
					# Hard by the water they stand whoever farms behind them.
					var flags := SWAY | (CLEARABLE if cl > GALLERY_KEEP_KM else 0)
					var stand := "tree_broadleaf/mature"
					var grow := lerpf(0.55, 1.05, turn)
					if tree:
						var cold := biome in [4, 9] and turn < 0.4
						stand = "tree_conifer/mature" if cold else ("tree_broadleaf/old" if turn > 0.72 else "tree_broadleaf/mature")
						grow = lerpf(0.95, 1.55, sd)
						if not cold and biome in DECIDUOUS_BIOMES:
							flags |= DECIDUOUS
						if not cold and biome in WILLOW_BIOMES and _hs(key, gx, gy, salt + 4) < 0.3:
							flags |= 2 << SPECIES_SHIFT
					# With its feet in the water a tree is as green as in the wet countries.
					_add(items, stand, where, unit * grow, turn * TAU, cell, 13 if biome in [11, 12] else biome, draw, flags,
						0.3 if tree else BUSH_SINK)
			# Seed short stands along the nearest bank. The tangent follows a bend, so
			# recheck each root against the actual channel before fitting it to land.
			if job["rich_cover"] and rc >= 0.0 and rc < 0.036 and biome in [4, 7, 8, 9, 11, 12, 13, 14]:
				var thicket := smoothstep(0.33, 0.64, _vnoise(px, py, 0.038, 161))
				for b in int(32 * thicket):
					var salt := 193 + 5 * b
					var sd := _hs(key, gx, gy, salt)
					var off := 0.0016 + 0.010 * sd
					var along := (_hs(key, gx, gy, salt + 1) - 0.5) * spacing * 0.72
					var root := (middle + (away * (half + off) + tangent * along) / planet_km).normalized()
					var cl: float = sim_ref.river_clearance(root)
					if cl < 0.001 or cl > 0.018:
						continue
					var variant := "osier" if cl > (0.002 if biome in [13, 14] else 0.004) else ("reeds" if sd < 0.13 else "cattail")
					if not variant in vmap.get("reeds", []):
						continue
					var scale_m := lerpf(0.64, 1.82, _hs(key, gx, gy, salt + 2))
					if biome in [13, 14] and variant == "osier":
						scale_m *= 1.85
					_add(items, "reeds/" + variant, root * at.length(), unit * scale_m,
						TAU * _hs(key, gx, gy, salt + 3), cell, biome, sd, SWAY, 0.08)
			for b in BANK_PER_SAMPLE:
				if fine and _hs(key, gx, gy, 131 + b * 5) >= BANK_FINE_KEEP:
					continue
				var off := bank_near + (bank_far - bank_near) * pow(_hs(key, gx, gy, 61 + b * 5), 1.6)
				var along := (_hs(key, gx, gy, 63 + b * 5) - 0.5) * spacing
				var wdir := (middle + (away * (half + off) + tangent * along) / planet_km).normalized()
				var cl: float = sim_ref.river_clearance(wdir)
				if cl < bank_near * 0.7 or cl > bank_far + 0.1:
					continue
				var wp := wdir * at.length()
				var kind_r := _hs(key, gx, gy, 65 + b * 5)
				var yaw_b := _hs(key, gx, gy, 67 + b * 5) * TAU
				var sd := _hs(key, gx, gy, 69 + b * 5)
				if wetbank and cl < 0.34 and kind_r < 0.38:
					var rv := _variant(vmap, "reeds", "cattail" if gk == GroundKind.PEAT else ("rushes" if biome in [3, 4, 5] else "reeds"), kind_r)
					if rv != "":
						_add(items, "reeds/" + rv, wp, unit * minf(1.0, lerpf(0.9, 1.5, sd)), yaw_b, cell, biome, sd, SWAY, 0.08)
				else:
					var sv := _variant(vmap, "bank_stones", "pebbles" if cl < 0.2 else ("cobbles" if kind_r < 0.82 else "boulders"), kind_r)
					if sv != "":
						_add(items, "bank_stones/" + sv, wp, unit * minf(1.0, lerpf(0.8, 1.5, sd)), yaw_b, cell, biome, sd, 0, 0.3)
	_finish(job, items)


# What stands on a mirror basin: plates of salt thrust up along the seams, and the chimneys of brine springs.
# Little of either: it is the level that makes it.
static func _salt(items: Dictionary, at: Vector3, unit: float, cell: int, slope: float, held: float, r1: float, r2: float, r3: float, fine: bool) -> void:
	var some := (0.16 if fine else 0.22) * (1.4 - held) + 0.02 * smoothstep(8.0, 30.0, slope)
	if r2 >= some:
		return
	var spring := r3 < 0.22
	_add(items, "boulders/rounded", at, unit * (lerpf(0.5, 1.5, r1) if spring else lerpf(0.55, 1.2, r1)), r1 * TAU, cell, 10, r3,
		(31 if spring else 30) << SPECIES_SHIFT, 0.05)


# The species (an index into SPECIES, 0: the family itself) a tree of `fam` shows in `biome`, `rc` km
# from a river, for draws `r` and `s` in 0..1 of its own, on a planet of Otherworld profile `ow`. On a
# strange planet its growths come first; each biome leads with one of them, so regions differ.
static func species_of(fam: String, biome: int, rc: float, r: float, ow := {}, s := 1.0) -> int:
	if fam != "tree_copse" and float(ow.get("strange", 0.0)) > 0.0:
		var odd := Otherworld.pick(Otherworld.TREES, "trees", ow, ODD_TREE_SHARE, s, r, biome)
		if odd != "":
			return SPECIES.find(odd)
	if fam == "tree_broadleaf" and rc < WILLOW_KM and biome in WILLOW_BIOMES and r < WILLOW_SHARE:
		return 2
	var swaps: Array = (SWAPS.get(biome, {}) as Dictionary).get(fam, [])
	for e in swaps:
		r -= float(e[1])
		if r < 0.0:
			return int(e[0])
	return 0


# The otherworld stone (its SPECIES code, 0 for none) a rock shows in `biome`, for draws `s` and `r`.
static func odd_rock_of(ow: Dictionary, biome: int, s: float, r: float) -> int:
	if float(ow.get("strange", 0.0)) <= 0.0:
		return 0
	var odd := Otherworld.pick(Otherworld.ROCKS, "rocks", ow, ODD_ROCK_SHARE, s, r, biome)
	return SPECIES.find("oddrock/" + odd) if odd != "" else 0


# After the fit: moves each tree or rock that carries a species to that species' mesh (a tree keeps
# its variant), clearing the bits. Every instance is kept; only its key changes.
static func split_species(items: Dictionary) -> void:
	for key in items.keys():
		var k := String(key)
		var cls := class_of(k.get_slice("/", 0))
		if cls != CLASS_TREE and cls != CLASS_ROCK:
			continue
		var a: PackedFloat32Array = items[key]
		var n := a.size() / 16
		var tagged := false
		for i in n:
			if int(a[i * 16 + 15]) & SPECIES_MASK:
				tagged = true
				break
		if not tagged:
			continue
		var variant := k.get_slice("/", 1)
		var parts := {}
		for i in n:
			var fl := int(a[i * 16 + 15])
			var sp := (fl & SPECIES_MASK) >> SPECIES_SHIFT
			var to := k
			if sp > 0 and sp < SPECIES.size():
				to = SPECIES[sp] if String(SPECIES[sp]).contains("/") else "%s/%s" % [SPECIES[sp], variant]
			var row := a.slice(i * 16, i * 16 + 16)
			row[15] = float(fl & ~SPECIES_MASK)
			var dst: PackedFloat32Array = parts.get(to, PackedFloat32Array())
			dst.append_array(row)
			parts[to] = dst
		items[key] = parts.get(k, PackedFloat32Array())
		for to in parts:
			if to != k:
				var have: PackedFloat32Array = items.get(to, PackedFloat32Array())
				have.append_array(parts[to])
				items[to] = have


static func _add(items: Dictionary, key: String, at: Vector3, s: float, yaw: float, cell: int, biome: int, seed: float, flags: int, sink := 0.3) -> void:
	var up := at.normalized()
	var ref := Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT
	var e := ref.cross(up).normalized()
	var nrt := up.cross(e)
	var right := (e * cos(yaw) + nrt * sin(yaw))
	var fwd := right.cross(up)
	var o := at - up * (s * sink)
	if not items.has(key):
		items[key] = PackedFloat32Array()
	var a: PackedFloat32Array = items[key]
	a.append_array([right.x * s, up.x * s, fwd.x * s, o.x,
		right.y * s, up.y * s, fwd.y * s, o.y,
		right.z * s, up.z * s, fwd.z * s, o.z,
		float(cell), float(biome), seed, float(flags)])
	items[key] = a


func _finish(job: Dictionary, items: Dictionary) -> void:
	var meta: Dictionary = _fit_meta_fine if job.fine else _fit_meta
	var tile: Dictionary = job.sim.scenery_fit_tile(job.center, job.patch_km, job.exaggeration,
		job.sea_m, DRY_MIN_M, job.planet_km, meta.models, meta.positions, meta.sizes,
		meta.broad, meta.margin_models if job.rich_cover else meta.reeds, items, job.centre)
	split_species(tile["items"])
	tile.centre = job.centre
	tile.lot = job.lot
	tile.ground_mask = job.ground_mask
	tile.fine = job.fine
	_lock.lock()
	_done[job.key] = tile
	_lock.unlock()


# Keep the fitted tile so removing a village opens the space again.
func _tile_for_draw(tile: Dictionary) -> Dictionary:
	if tile.has("draw") and tile.draw_revision == _clearance_seen:
		return tile.draw
	var draw: Dictionary = main.sim.scenery_filter_clearances(tile.bounds, _fit_meta.models,
		_fit_meta.positions, _fit_meta.sizes, tile.items, tile.centre)
	tile.draw_revision = _clearance_seen
	if not draw.filtered and tile.has("draw") and not tile.draw.filtered:
		return tile.draw
	_tile_serial += 1
	draw.id = _tile_serial
	tile.draw = draw
	return draw


func _reap_tasks(all: bool) -> void:
	var left: Array = []
	for id in _tasks:
		if all or WorkerThreadPool.is_task_completed(id):
			WorkerThreadPool.wait_for_task_completion(id)
		else:
			left.append(id)
	_tasks = left


func _exit_tree() -> void:
	_reap_tasks(true)


func _collect() -> void:
	_reap_tasks(false)
	_lock.lock()
	var done := _done
	_done = {}
	_lock.unlock()
	if done.is_empty():
		return
	for key in done:
		_pending.erase(key)
		var t: Dictionary = done[key]
		if t["lot"] != _lot:
			continue
		# Keep displaying the latest completed tile even if a sibling or stitch mask changed during sampling;
		# the next scan will schedule a background refresh without ever leaving a bare hole.
		_tile_serial += 1
		t["id"] = _tile_serial
		if (key as Vector3i).x >= FINE_BIT:
			_ftiles[key] = t
			_fdirty = true
			continue
		_tiles[key] = t
		_bands_key = ""  # new tiles: draw them
		_dirty = true


# Sliced like the scan: the tiles are gathered into per-mesh lists a few at a time, so no frame pays for all.
func _rebuild_if_changed() -> void:
	var ts := Time.get_ticks_usec()
	if _rb.is_empty():
		var keys := _assign.keys()
		keys.sort()
		var parts := PackedInt32Array()
		var bandv := []
		var live := []
		for k in keys:
			if _tiles.has(k):
				parts.append(_tiles[k]["id"])
				parts.append(_assign[k])
				live.append(k)
				bandv.append(_assign[k])
		var sig := "%d:%d" % [hash(parts), parts.size()]
		if sig == _bands_key:
			return
		_bands_key = sig
		_rb = {"keys": live, "bands": bandv, "i": 0, "bufs": {}}
	var keys: Array = _rb["keys"]
	var bandv: Array = _rb["bands"]
	var bufs: Dictionary = _rb["bufs"]
	var i: int = _rb["i"]
	while i < keys.size():
		if Time.get_ticks_usec() - ts > REBUILD_SLICE_US:
			break
		var bands: int = bandv[i]
		var t: Dictionary = _tiles.get(keys[i], {})
		i += 1
		if t.is_empty():
			continue
		var tile_bounds: AABB = t["bounds"]
		var anchor: Vector3 = t["centre"]
		t = _tile_for_draw(t)
		for item in t["items"]:
			var meta: Array = _item_meta.get(item, [])
			if meta.is_empty():
				var s_item := String(item)
				meta = [class_of(s_item.get_slice("/", 0)) * 3, s_item + "/LOD0", s_item + "/LOD1", s_item + "/CARD"]
				_item_meta[item] = meta
			var shift: int = meta[0]
			for band in 3:
				if (bands & (1 << (band + shift))) == 0:
					continue
				var mk: String = meta[band + 1]
				if not bufs.has(mk):
					bufs[mk] = [[], [], tile_bounds, true, []]
				else:
					bufs[mk][2] = (bufs[mk][2] as AABB).merge(tile_bounds)
				var thin: bool = band == 2 and (bands & FAR_TILE) != 0 and (t["far"] as Dictionary).has(item)
				bufs[mk][0].append(t["far"][item] if thin else t["items"][item])
				bufs[mk][1].append(t["id"] * 2 + (1 if thin else 0))
				bufs[mk][4].append(anchor)
	_rb["i"] = i
	if i >= keys.size():
		for mk in _mmi:
			var e: Array = bufs.get(mk, [[], [], AABB(), false, []])
			var sig_mk := "%d:%d" % [hash(e[1]), (e[1] as Array).size()]
			if _up.get("mk", "") == mk:
				_up = {}   # a join under way holds the old tiles
			if sig_mk == _mk_sig.get(mk, "-") and (_mmi[mk] as Node3D).position == _draw_at:
				_uploads.erase(mk)
				continue  # the same tiles at the same band: the buffer stands
			_uploads[mk] = [sig_mk, e[0], e[2], e[3], e[4]]
		_rb = {}
	main._prof("scenery_rebuild", ts)


# Uploads the changed buffers, joining each one's parts a slice at a time: a long frame lets
# the GPU slow its clock, and the frames after it pay for that.
func _upload() -> void:
	var ts := Time.get_ticks_usec()
	while Time.get_ticks_usec() - ts < UPLOAD_US:
		if _up.is_empty():
			if _uploads.is_empty():
				break
			var mk: String = _uploads.keys()[0]
			var upload: Array = _uploads[mk]
			_uploads.erase(mk)
			_up = {"mk": mk, "sig": upload[0], "parts": upload[1], "bounds": upload[2], "has_bounds": upload[3],
				"anchors": upload[4], "at": _draw_at, "i": 0, "b": PackedFloat32Array()}
		var parts: Array = _up["parts"]
		var anchors: Array = _up["anchors"]
		var at: Vector3 = _up["at"]
		var b: PackedFloat32Array = _up["b"]   # (packed arrays copy on access: join into a local)
		var i: int = _up["i"]
		while i < parts.size() and Time.get_ticks_usec() - ts < UPLOAD_US:
			# Both anchors are float32 and near each other: their difference is exact.
			b.append_array(SimCore.offset_instances(parts[i], (anchors[i] as Vector3) - at))
			i += 1
		if i < parts.size():
			_up["b"] = b
			_up["i"] = i
			break
		var mk2: String = _up["mk"]
		_mk_sig[mk2] = _up["sig"]
		var mmi: MultiMeshInstance3D = _mmi[mk2]
		var mm: MultiMesh = mmi.multimesh
		var count := b.size() / 16
		instances_drawn += count - mm.instance_count
		if mm.instance_count != count:
			mm.instance_count = count
		mmi.position = at
		if count > 0:
			mm.buffer = b
			if bool(_up["has_bounds"]):
				var box: AABB = _up["bounds"]
				box.position -= at
				mmi.custom_aabb = box.grow(0.002)
		# Hide empty MultiMeshes so culling never pays a draw call for an unused variant/LOD.
		mmi.visible = count > 0
		_up = {}
	main._prof("scenery_upload", ts)
