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
const CLASS_SPECS := [
	{"bands": [24.0, 72.0, 270.0], "blend": [5.0, 15.0, 40.0], "fade": 40.0, "cards": true},    # trees (were 168 km out)
	{"bands": [24.0, 74.0, 274.0], "blend": [5.0, 15.0, 40.0], "fade": 40.0, "cards": true},    # rocks (were 175 km out)
	{"bands": [28.0, 86.0, 86.0], "blend": [5.0, 14.0, 14.0], "fade": 24.0, "cards": false},      # ground cover
	{"bands": [28.0, 86.0, 86.0], "blend": [5.0, 14.0, 14.0], "fade": 24.0, "cards": false},    # bank stones
]
const FAR_TILE := 1 << 12          # in a tile's band bits: it lies far out, its tree cards use the thinned set
const FAR_TILE_FRAC := 0.8
const FAR_COMMIT_MS := 1500
const LOW_SPECS := [
	{"bands": [24.0, 72.0, 168.0], "blend": [5.0, 15.0, 32.0], "fade": 30.0, "cards": true},
	{"bands": [24.0, 74.0, 175.0], "blend": [5.0, 15.0, 32.0], "fade": 30.0, "cards": true},
	{"bands": [26.0, 70.0, 70.0], "blend": [5.0, 12.0, 12.0], "fade": 22.0, "cards": false},      # ground cover
	{"bands": [26.0, 70.0, 70.0], "blend": [5.0, 12.0, 12.0], "fade": 22.0, "cards": false},      # bank stones
]
const FAR_THIN_KM := 150.0          # the far tree card thins out from here to its outer edge (scenery.gdshader thin_range)
const TILE_REACH := TILE_KM * 0.73     # tile diagonal from its centre, including placement jitter
const TILES_PER_FRAME := 1          # sampled per frame (the core's calls run on the main thread)
const RESCAN_S := 0.25
const REBUILD_SLICE_US := 250
const SCAN_SLICE_US := 200          # a frame's share of the tile scan
const REBUILD_S := 0.23             # new tiles and band changes are drawn at most this often
const UPLOAD_US := 300             # buffer uploads a frame (µs)
const MAX_TILES := 2600             # tiles held before the farthest out of sight are forgotten

const DRY_MIN_M := 2.0              # a sample is land when the drawn ground stands this far above the sea
const TREE_RIVER_KM := 0.8          # a tree keeps this far from a river's bank (its crown is about 0.7 km across at the diorama scale)
const STONE_RIVER_KM := 0.4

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
}
const DECIDUOUS_BIOMES := [4, 7, 8, 9]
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
	"oddrock/ice_spire", "oddrock/ring_arch"]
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
}
const WILLOW_BIOMES := [7, 8, 11, 13]   # where broadleaves by the water are often willows
const WILLOW_KM := 2.5                  # within this of a river's bank
const WILLOW_SHARE := 0.6
const ROCKS := ["rounded", "slab", "split"]

const COVER_SCALE := {   # model scale low and high by family: ART models ground cover about 1 m tall; at the diorama scale it needs about 1.5 to 2 m to read beside a 5 m young tree
	"grass": [2.4, 3.6], "flowers": [2.2, 3.0], "shrub": [1.6, 2.4], "reeds": [1.2, 1.8], "cactus": [1.4, 2.2], "deadwood": [1.0, 1.4],
}
const BANK_NEAR_KM := 0.06           # bank stones and reeds stand from the water's edge out to this band
const BANK_FAR_KM := 0.62
const COVER_BIOME := {   # biome -> chance a ground-cover place holds something (before the fields below)
	3: 0.30, 4: 0.45, 5: 0.12, 6: 0.08, 7: 0.75, 8: 0.60, 9: 0.75, 10: 0.04, 11: 0.45, 12: 0.50, 13: 0.60, 14: 0.70,
}
const COVER_PER_SAMPLE := 6          # candidate ground-cover places a sample (kept few: each tile has 289 samples)
const BANK_PER_SAMPLE := 6

var main: Node
var _mmi := {}                  # "<family>/<variant>/<LOD>" -> MultiMeshInstance3D
var _tiles := {}                # Vector2i -> {"centre": Vector3, "items": {variant key: PackedFloat32Array}}
var _pending := {}              # Vector2i -> true while a worker places it
var _done := {}                 # results from the workers (under _lock)
var _lock := Mutex.new()
var _geo_key := ""
var _frame: Array = []          # up, north, east at the patch centre
var _planet_km := 6371.0
var _biomes := PackedByteArray()  # texture B (half floats: the biome in the first)
var _bands_key := ""
var _scan_ms := 0
var _last_cam := Vector3.ZERO
var _wanted: Array = []         # tiles to sample, nearest first
var _assign := {}               # Vector2i -> bitset of the bands its instances may draw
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
var _sc_on := false              # a sliced scan is under way
var _sc := {}
static var _variants_cache := {}
var _item_meta := {}
var _asset_bounds := {}
var _fit_meta := {}
var _clearance_seen := -1
var _otherworld := {}                # Otherworld.profile of the planet the tiles were placed for


# The class of a family: how it is placed, banded and drawn.
static func class_of(fam: String) -> int:
	if fam.begins_with("tree_"):
		return CLASS_TREE
	if fam == "bank_stones":
		return CLASS_BANK
	if SceneryAssets.COVER_FAMILIES.has(fam):
		return CLASS_COVER
	return CLASS_ROCK


static func class_spec(cls: int, rs: float) -> Dictionary:
	var sp: Dictionary = CLASS_SPECS[cls]
	if GraphicsQuality.level() == GraphicsQuality.LOW:
		sp = LOW_SPECS[cls]   # Low keeps its own reach: Far-View's for trees and rocks (the far cards are what its horizon views pay for), the old 26 and 70 km for cover and banks
	var b: Array = sp["bands"]
	var bl: Array = sp["blend"]
	return {
		"bands": [float(b[0]) * rs, float(b[1]) * rs, float(b[2]) * rs],
		"blend": [float(bl[0]) * rs, float(bl[1]) * rs, float(bl[2]) * rs],
		"fade": float(sp["fade"]) * rs,
		"n": 3 if sp["cards"] else 2,
	}


static func band_spec(fam: String, rs: float) -> Dictionary:
	return class_spec(class_of(fam), rs)


func setup(main_node: Node) -> void:
	main = main_node
	name = "Scenery"
	var density := PackedFloat32Array()
	density.resize(16)
	for biome in PLANTS:
		density[biome] = PLANTS[biome][0]
	main.region_view.set_tree_density(density)
	SceneryAssets.load_all()
	var plant_mat := SceneryAssets.material(main, 0)
	var stone_mat := SceneryAssets.material(main, 3)
	var cover_mat := SceneryAssets.material(main, 7)
	for key in SceneryAssets.keys():
		var fam: String = key.get_slice("/", 0)
		if fam.begins_with("tree_"):
			_make(key, plant_mat)
		elif SceneryAssets.ROCK_FAMILIES.has(fam):
			if class_of(fam) == CLASS_BANK and String(key).ends_with("CARD"):
				continue
			_make(key, stone_mat)
		elif SceneryAssets.COVER_FAMILIES.has(fam):
			if not String(key).ends_with("CARD"):
				_make(key, cover_mat)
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
	return fam == "oddrock" or SPECIES.has(fam)


func _make(key: String, mat: ShaderMaterial) -> void:
	var inst := MultiMeshInstance3D.new()
	if key.begins_with("tree_") and key.ends_with("/LOD0"):
		inst.lod_bias = 3.0
	inst.name = key.replace("/", "_")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = false
	mm.use_custom_data = true
	mm.mesh = SceneryAssets.mesh(key)
	inst.multimesh = mm
	if not key.ends_with("/CARD"):
		var base := key.substr(0, key.length() - 5)
		var bounds := mm.mesh.get_aabb()
		_asset_bounds[base] = bounds.merge(_asset_bounds[base]) if _asset_bounds.has(base) else bounds
	inst.material_override = mat
	# Trees and rocks cast the sun's shadows close and at middle range (LOD0 and LOD1); the far
	# cards and the ground cover do not (their shadow is the ground's own shading).
	var near_lod := String(key).ends_with("/LOD0") or String(key).ends_with("/LOD1")
	var casts := near_lod and class_of(String(key).get_slice("/", 0)) != CLASS_COVER
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if casts else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	inst.visible = false   # shown once it holds instances (_upload)
	add_child(inst)
	_mmi[key] = inst


func clear() -> void:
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
	instances_drawn = 0


func _process(_delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	_step()
	main._prof("scenery", t0)


func _step() -> void:
	var rv = main.region_view
	if not enabled or not rv.close or main.state.is_empty() or not main.state.get("locked", false) or not main.society_view.visible:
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
	# Low places half the ground cover (the job's cover_scale), so a switch to or from Low re-places the tiles.
	var geo := "%s|%.1f|%d|%.3f|%d|%d|%d|%d|%d" % [str(rv.center), rv.radius_km, rv.side, main.globe.exaggeration_now,
		int(so.get("land_serial", 0)), int(main.state.get("grid_generation", -1)), main.society_view.river_mask.serial, GroundKind.serial,
		int(GraphicsQuality.level() == GraphicsQuality.LOW)]
	# The planet's strangeness re-places the land only when a trait or its quarter-step changes.
	var ow := Otherworld.profile(main.state)
	geo += "|" + Otherworld.key(ow)
	if geo != _geo_key:
		_otherworld = ow
		clear()
		_geo_key = geo
		_frame = RegionView.frame_at(rv.center)
		_planet_km = main.state.get("params", {}).get("radius_km", 6371.0)
		_biomes = main.sim.get_texture_b()
		_apply_bands(true)
	else:
		_apply_bands(false)
	_collect()
	if _clearance_seen != main.society_view.places.clearance_serial:
		_clearance_seen = main.society_view.places.clearance_serial
		_bands_key = ""
		_rb.clear()
		_dirty = true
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
	elif now - _scan_ms >= RESCAN_S * 1000.0 or cam.global_position.distance_to(_last_cam) * _planet_km > 8.0:
		_scan_ms = now
		_last_cam = cam.global_position
		var ts := Time.get_ticks_usec()
		_scan_begin(cam)
		main._prof("scenery_scan", ts)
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


func apply_quality() -> void:
	_apply_bands(true)
	_bands_key = ""
	_scan_ms = 0
	_dirty = true


func _apply_bands(force: bool) -> void:
	var rs := GraphicsQuality.range_scale()
	var sk := "%.1f|%.2f" % [_planet_km, rs]
	if not force and sk == _band_spec_key:
		return
	_band_spec_key = sk
	for key in _mmi:
		var instance: MultiMeshInstance3D = _mmi[key]
		var fam := String(key).get_slice("/", 0)
		var cls := class_of(fam)
		var spec := class_spec(cls, rs)
		var bands: Array = spec["bands"]
		var blends: Array = spec["blend"]
		var band := ["LOD0", "LOD1", "CARD"].find(String(key).get_file())
		var last: int = int(spec["n"]) - 1
		instance.set_instance_shader_parameter("foliage_range", true)
		instance.set_instance_shader_parameter("lod_near", 0.0 if band == 0 else float(bands[band - 1]) / _planet_km)
		instance.set_instance_shader_parameter("lod_far", float(bands[band]) / _planet_km)
		instance.set_instance_shader_parameter("foliage_blend", Vector2(
			0.0 if band == 0 else float(blends[band - 1]), float(blends[band])) / _planet_km)
		instance.set_instance_shader_parameter("fade_out", (float(spec["fade"]) / _planet_km) if band == last else 0.0)
		# The far tree card thins toward its outer edge.
		var thin := Vector2.ZERO
		if cls == CLASS_TREE and band == 2 and GraphicsQuality.level() != GraphicsQuality.LOW:
			thin = Vector2(FAR_THIN_KM * rs, float(bands[2])) / _planet_km
		instance.set_instance_shader_parameter("thin_range", thin)
	var t_far := class_spec(CLASS_TREE, rs)
	var b_far := class_spec(CLASS_ROCK, rs)
	main.region_view.set_scenery_handoffs(
		Vector2(float(t_far["bands"][2]) - float(t_far["blend"][2]), float(t_far["bands"][2]) + float(t_far["blend"][2])),
		Vector2(float(b_far["bands"][2]) - float(b_far["blend"][2]), float(b_far["bands"][2]) + float(b_far["blend"][2]))
	)


# Local km (east, north of the patch centre) to a direction.
func _dir(x: float, y: float) -> Vector3:
	var up: Vector3 = _frame[0]
	var r := sqrt(x * x + y * y)
	if r < 1e-6:
		return up
	var a := r / _planet_km
	return (up * cos(a) + ((_frame[2] as Vector3) * x + (_frame[1] as Vector3) * y) * (sin(a) / r)).normalized()


# Direction to local km (east, north of the patch centre): exact spherical inverse of _dir().
func _local_km(dir: Vector3) -> Vector2:
	var up: Vector3 = _frame[0]
	var d := dir.normalized()
	var tang := d - up * d.dot(up)
	var len_t := tang.length()
	if len_t < 1e-7:
		return Vector2.ZERO
	var r := acos(clampf(d.dot(up), -1.0, 1.0)) * _planet_km
	var unit_t := tang / len_t
	return Vector2(unit_t.dot(_frame[2] as Vector3), unit_t.dot(_frame[1] as Vector3)) * r


# Which tiles are wanted, and at which band: those within the far band of the
# camera that the camera can see, scanning around the sub-camera point so
# oblique horizon views never clip foreground tiles.
# The scan runs in slices (a few columns of tiles a frame) so the wider reach costs no one frame a
# spike; _scan() runs it whole, for the capture drivers.
func _scan(cam: Camera3D) -> void:
	_scan_begin(cam)
	while _sc_on:
		_scan_step(false)


func _scan_begin(cam: Camera3D) -> void:
	_sc_on = false
	var rv = main.region_view
	var rs := GraphicsQuality.range_scale()
	var specs := []
	var max_far := 0.0
	for cls in CLASS_SPECS.size():
		var sp := class_spec(cls, rs)
		specs.append(sp)
		max_far = maxf(max_far, float(sp["bands"][int(sp["n"]) - 1]) + float(sp["blend"][int(sp["n"]) - 1]))
	max_far += TILE_REACH
	var cam_pos := cam.global_position
	var cam_alt_km := (cam_pos.length() - 1.0) * _planet_km
	if cam_alt_km > max_far + TILE_KM:
		if not _assign.is_empty() or not _wanted.is_empty():
			_assign.clear()
			_wanted.clear()
			_dirty = true
		return
	var c_xy := _local_km(cam_pos.normalized())
	var reach_km := sqrt(maxf(0.0, max_far * max_far - cam_alt_km * cam_alt_km)) + TILE_KM
	var reach_sq := reach_km * reach_km
	var i0 := int(floor((c_xy.x - reach_km) / TILE_KM))
	var i1 := int(floor((c_xy.x + reach_km) / TILE_KM))
	var j0 := int(floor((c_xy.y - reach_km) / TILE_KM))
	var j1 := int(floor((c_xy.y + reach_km) / TILE_KM))
	var patch_lim := float(rv.radius_km) + TILE_KM
	var patch_lim_sq := patch_lim * patch_lim
	var planes: Array[Plane] = cam.get_frustum()
	var has_frustum := planes.size() == 6
	var tile_r := (TILE_REACH * 1.15) / _planet_km
	var vp := Vector2.ZERO if has_frustum else get_viewport().get_visible_rect().size
	_sc = {"cam": cam, "specs": specs, "max_far": max_far, "cam_pos": cam_pos, "c_xy": c_xy, "reach_sq": reach_sq, "i": i0, "i1": i1,
		"j0": j0, "j1": j1, "patch_lim_sq": patch_lim_sq, "planes": planes, "has_frustum": has_frustum, "tile_r": tile_r, "vp": vp,
		"assign": {}, "want": []}
	_sc_on = true


func _scan_step(sliced: bool) -> void:
	var t0 := Time.get_ticks_usec()
	var cam: Camera3D = _sc["cam"]
	var specs: Array = _sc["specs"]
	var max_far: float = _sc["max_far"]
	var cam_pos: Vector3 = _sc["cam_pos"]
	var c_xy: Vector2 = _sc["c_xy"]
	var reach_sq: float = _sc["reach_sq"]
	var i1: int = _sc["i1"]
	var j0: int = _sc["j0"]
	var j1: int = _sc["j1"]
	var patch_lim_sq: float = _sc["patch_lim_sq"]
	var planes: Array[Plane] = _sc["planes"]
	var has_frustum: bool = _sc["has_frustum"]
	var tile_r: float = _sc["tile_r"]
	var vp: Vector2 = _sc["vp"]
	var assign: Dictionary = _sc["assign"]
	var want: Array = _sc["want"]
	for i in range(int(_sc["i"]), i1 + 1):
		if sliced and Time.get_ticks_usec() - t0 > SCAN_SLICE_US:
			_sc["i"] = i
			return
		var cx := (i + 0.5) * TILE_KM
		var dx := cx - c_xy.x
		var dx_sq := dx * dx
		if dx_sq > reach_sq:
			continue
		for j in range(j0, j1 + 1):
			var cy := (j + 0.5) * TILE_KM
			var dy := cy - c_xy.y
			if dx_sq + dy * dy > reach_sq:
				continue
			if cx * cx + cy * cy > patch_lim_sq:
				continue
			var key := Vector2i(i, j)
			var centre: Vector3 = _tiles[key]["centre"] if _tiles.has(key) else _dir(cx, cy)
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
				if cam.is_position_behind(centre):
					continue
				var s := cam.unproject_position(centre)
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
				bands |= FAR_TILE   # its tree cards draw thinned (the shader thins them by distance as well)
			assign[key] = bands
			if not _pending.has(key) and not _tiles.has(key):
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
	while n < TILES_PER_FRAME and not _wanted.is_empty():
		var w: Array = _wanted.pop_front()
		var key: Vector2i = w[1]
		if _pending.has(key) or _tiles.has(key):
			continue
		var ts := Time.get_ticks_usec()
		_sample(key)
		main._prof("scenery_sample", ts)
		n += 1


# Every LOD uses these same samples. A worker selects and places trees and stones.
func _sample(key: Vector2i) -> void:
	var dirs := PackedVector3Array()
	var steps := int(round(TILE_KM / SPACING_KM))
	var spacing := SPACING_KM
	var x0 := key.x * TILE_KM
	var y0 := key.y * TILE_KM
	for gy in steps:
		for gx in steps:
			var h := _hash3(key.x * 977 + gx, key.y * 613 + gy, 11)
			var h2 := _hash3(key.x * 389 + gx, key.y * 211 + gy, 29)
			dirs.append(_dir(x0 + (gx + 0.15 + 0.7 * h) * spacing, y0 + (gy + 0.15 + 0.7 * h2) * spacing))
	var rv = main.region_view
	var pts: PackedVector3Array = main.sim.surface_points(rv.center, rv.radius_km, dirs, main.globe.exaggeration_now, true)
	var ms: Dictionary = main.sim.map_samples(dirs, false)
	_pending[key] = true
	var job := {"key": key, "steps": steps, "spacing": spacing, "pts": pts, "cells": ms.get("cells", PackedInt32Array()),
		"biomes": _biomes, "planet_km": _planet_km,
		"patch_km": rv.radius_km, "center": rv.center, "sim": main.sim, "centre": _dir(x0 + TILE_KM * 0.5, y0 + TILE_KM * 0.5), "geo": _geo_key,
		"ground": _ground_cells(), "wetness": GroundKind.wetness(), "variants": _variants_map(),
		"cover_scale": 0.5 if GraphicsQuality.level() == GraphicsQuality.LOW else 1.0,
		"rivers": main.society_view.river_mask, "sea_m": float(main.state.get("params", {}).get("ocean_level_m", 0.0)),
		"exaggeration": main.globe.exaggeration_now, "otherworld": _otherworld}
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


# A hash for a sample of a tile and a purpose (a salt), 0..1.
static func _hs(key: Vector2i, gx: int, gy: int, salt: int) -> float:
	return _hash3(key.x * 1031 + gx * 7 + salt * 3, key.y * 1049 + gy * 11 + salt * 5, salt)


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
		w.append(["cactus", "column" if r2 < 0.35 else ("prickly" if r2 < 0.8 else "barrel"), 1.0 if biome == 10 else 0.5])
		w.append(["grass", "dry", 0.7])
		w.append(["shrub", "bare", 0.35])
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


# On a worker: where each tree, stone and bit of ground cover of a tile stands.
func _place(job: Dictionary) -> void:
	var key: Vector2i = job["key"]
	var steps: int = job["steps"]
	var pts: PackedVector3Array = job["pts"]
	var cells: PackedInt32Array = job["cells"]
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
	# Sprint 14: land by the ground as drawn (the sample's own point), and clear of the drawn rivers.
	var rivers: RiverMask = job["rivers"]
	var sea_m: float = job["sea_m"]
	var per_m := float(job["exaggeration"]) / (planet_km * 1000.0)   # drawn radius per metre of height
	# Reuse the ground already sampled for placement for slopes and treelines.
	var height := PackedFloat32Array()
	height.resize(n)
	var wet := PackedByteArray()
	wet.resize(n)
	for k in n:
		height[k] = (pts[k].length() - 1.0) / per_m - sea_m
		wet[k] = 1 if height[k] < DRY_MIN_M else 0
	var p_tree := spacing * spacing * 0.5
	var has_rivers := not rivers.is_empty()
	for idx in n:
		var h: float = height[idx]
		if h < 4.0 or wet[idx] == 1:
			continue  # the sea and the shore's edge, as the land is drawn
		var gx := idx % steps
		var gy := idx / steps
		# Slope (m per km) from the neighbouring samples.
		var hx: float = height[idx + 1] if gx + 1 < steps else height[idx - 1]
		var hy: float = height[idx + steps] if gy + 1 < steps else height[idx - steps]
		var slope := maxf(absf(hx - h), absf(hy - h)) / spacing
		var cell: int = cells[idx]
		var biome := _biome(biomes, cell)
		var r1 := _hash3(key.x * 131 + gx, key.y * 151 + gy, 3)
		var r2 := _hash3(key.x * 71 + gx, key.y * 97 + gy, 7)
		var r3 := _hash3(key.x * 53 + gx, key.y * 37 + gy, 13)
		var at: Vector3 = pts[idx]
		var up := at.normalized()
		var side := up.cross(Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT).normalized()
		# The land's own fields: kind of ground, the dry-lush and young-old swings, glades, shore, river.
		var px := key.x * TILE_KM + (gx + 0.5) * spacing
		var py := key.y * TILE_KM + (gy + 0.5) * spacing
		var lush := _vnoise(px, py, 70.0, 101)
		if cell >= 0 and cell < wetness.size() and wetness[cell] != 128:
			lush = 0.7 * float(wetness[cell]) / 255.0 + 0.3 * lush   # the cell's rain against its biome's own range, with the swing of the noise
		var stand_age := _vnoise(px, py, 38.0, 103)
		var glade := _vnoise(px, py, 9.0, 107)
		var gk: int = ground[cell] if cell >= 0 and cell < ground.size() else GroundKind.LOAM
		var interior := gx > 0 and gy > 0 and gx + 1 < steps and gy + 1 < steps
		var dry_all := interior and wet[idx - 1] == 0 and wet[idx + 1] == 0 and wet[idx - steps] == 0 and wet[idx + steps] == 0
		var shore := h < 10.0 or (interior and not dry_all)
		var near: Array = rivers.nearest(rivers.local_of(at)) if has_rivers else []
		var rc: float = near[0] if has_rivers else 1.0e9
		var placed := false
		# Trees: by the biome, thinner on dry land and in glades, young or old stands by the stand-age field.
		if PLANTS.has(biome) and slope < 320.0:
			var spec: Array = PLANTS[biome]
			# Thinner on steep ground, none on cliffs or above the treeline.
			var density: float = spec[0]
			density *= lerpf(0.82, 1.14, lush) * (1.0 - 0.6 * smoothstep(0.76, 0.9, glade))
			# Moisture supports belts of trees along the bank even on open grassland.
			if rc < 5.0 and biome in [4, 7, 8, 9, 11]:
				density = maxf(density, (1.0 - smoothstep(1.0, 5.0, rc)) * (0.6 + 0.55 * lush))
			if shore and biome in [10, 11, 12, 13, 14]:
				density = maxf(density, 0.48 * (1.0 - smoothstep(20.0, 105.0, slope)))
			density *= (1.0 - smoothstep(180.0, 320.0, slope)) * (1.0 - smoothstep(2300.0, 3300.0, h))
			for t in 2:
				# Two places a sample: the sample itself, and one beside it on the same ground.
				var q1 := r1 if t == 0 else _hash3(key.x * 59 + gx, key.y * 83 + gy, 17)
				if q1 >= density * p_tree:
					continue
				var q2 := r2 if t == 0 else _hash3(key.x * 31 + gx, key.y * 43 + gy, 19)
				var q3 := r3 if t == 0 else _hash3(key.x * 17 + gx, key.y * 23 + gy, 23)
				var where := at
				if t == 1:
					var off := side.rotated(up, q3 * TAU) * (spacing * 0.45 / planet_km) * at.length()
					where = at + off
					# The place beside it is a guess at the ground: it needs dry ground all round.
					if not dry_all:
						continue
				if has_rivers and rivers.clearance(rivers.local_of(where)) < TREE_RIVER_KM:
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
				var pick := q2 * total
				for ei in spec[1].size():
					var e: Array = spec[1][ei]
					pick -= float(weights[ei])
					if pick <= 0.0 or ei == spec[1].size() - 1:
						var fam: String = e[0]
						var variant: String = e[1]
						# Mixed-age stands along cold valleys and palms on warm, low beaches.
						if fam == "tree_conifer" and variant == "mature" and q3 < 0.72 and slope < 145.0:
							fam = "tree_copse"
							variant = "spruce"
						elif shore and biome in [10, 11, 12, 13, 14] and q3 < 0.68:
							fam = "tree_palm"
							variant = "mature"
						var flags := SWAY | CLEARABLE
						if fam == "tree_broadleaf" and biome in DECIDUOUS_BIOMES:
							flags |= DECIDUOUS
						var sp := species_of(fam, biome, rc, _hash3(key.x * 71 + gx, key.y * 97 + gy, 31 + t), ow,
							_hash3(key.x * 29 + gx, key.y * 61 + gy, 71 + t))
						if sp > 0:
							flags |= sp << SPECIES_SHIFT
							if sp <= 2 and biome in DECIDUOUS_BIOMES:
								flags |= DECIDUOUS   # birch and willow turn in autumn too
							elif sp > 5:
								flags &= ~DECIDUOUS   # an otherworld's growth keeps its colour
						_add(items, "%s/%s" % [fam, variant], where, unit * lerpf(0.80, 1.18, q3), q3 * TAU, cell, biome, q1 / maxf(density * p_tree, 1e-4), flags)
						placed = true
						break
		var tree_here := placed
		# Stones: boulders on steep and high ground and in the deserts, as before; then the landscape's
		# own rocks by the kind of ground (outcrops on rock, basalt on volcanic ground, mesas in arid
		# country, stacks and shelves on the shore, scree below steep slopes and erratics on till).
		if not placed and (rc >= STONE_RIVER_KM):
			var dry := 1.0 if biome in [5, 6, 10] else 0.0
			var p_b := 0.012 + 0.16 * smoothstep(120.0, 420.0, slope) + 0.06 * smoothstep(1500.0, 3000.0, h) + 0.035 * dry
			var odd_rock := odd_rock_of(ow, biome, _hash3(key.x * 43 + gx, key.y * 47 + gy, 73), _hash3(key.x * 67 + gx, key.y * 19 + gy, 79)) << SPECIES_SHIFT
			if r2 < p_b:
				_add(items, "boulders/" + ROCKS[int(r3 * 2.999)], at, unit * lerpf(0.7, 1.7, r1), r1 * TAU, cell, biome, r3, (BUFF_PALE if biome in [6, 10] else 0) | odd_rock, 0.3)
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
					_add(items, "%s/%s" % [fam, variant], at, unit * lerpf(lo, hi, r1), r1 * TAU, cell, biome, r3, warm | odd_rock, 0.3)
		# Ground cover: a few places a sample, by the biome's cover, the dry-lush field, glades and the
		# forest floor. Never on the water; keeps off steep ground; thin where snow lies deep (higher up).
		var pf: float = COVER_BIOME.get(biome, 0.0)
		if pf > 0.0 and slope < 340.0 and h < 3400.0:
			pf *= float(job["cover_scale"]) * 1.5 * (0.55 + 0.9 * lush) * (1.0 - smoothstep(160.0, 340.0, slope)) * (1.0 + 0.7 * smoothstep(0.62, 0.8, glade))
			pf *= (1.25 if tree_here else 1.0) * (1.0 - smoothstep(2400.0, 3400.0, h))
			var ctx := {}
			for c in (COVER_PER_SAMPLE if dry_all else 1):
				if _hs(key, gx, gy, 41 + c * 7) >= pf:
					continue
				var where := at
				if c > 0:
					where = at + side.rotated(up, _hs(key, gx, gy, 43 + c * 7) * TAU) * (spacing * 0.5 * _hs(key, gx, gy, 45 + c * 7) / planet_km) * at.length()
				if has_rivers and c > 0 and rivers.clearance(rivers.local_of(where)) < 0.05:
					continue
				if ctx.is_empty():
					ctx = {"biome": biome, "gk": gk, "h": h, "lush": lush, "glade": glade, "shore": shore, "tree": tree_here,
						"patch": _vnoise(px, py, 5.0, 109)}
				var pickc := _cover_pick(ctx, vmap, _hs(key, gx, gy, 47 + c * 7), _hs(key, gx, gy, 49 + c * 7))
				if pickc.is_empty():
					continue
				var yaw := _hs(key, gx, gy, 51 + c * 7) * TAU
				_add(items, "%s/%s" % [pickc[0], pickc[1]], where, unit * lerpf(float(pickc[2]), float(pickc[3]), _hs(key, gx, gy, 53 + c * 7)),
					yaw, cell, biome, _hs(key, gx, gy, 55 + c * 7), int(pickc[4]), 0.08)
		# Rivers' banks: stones just outside the water on both banks, reeds where the bank is wet.
		if has_rivers and rc < 1.4 and (not (vmap.get("bank_stones", []) as Array).is_empty() or not (vmap.get("reeds", []) as Array).is_empty()):
			var middle: Vector2 = near[2]
			var away: Vector2 = near[1]
			var half: float = near[3]
			var tangent := away.orthogonal()
			var wetbank: bool = lush > 0.4 or gk == GroundKind.ALLUVIUM or gk == GroundKind.PEAT
			for b in BANK_PER_SAMPLE:
				var off := BANK_NEAR_KM + (BANK_FAR_KM - BANK_NEAR_KM) * pow(_hs(key, gx, gy, 61 + b * 5), 1.6)
				var along := (_hs(key, gx, gy, 63 + b * 5) - 0.5) * spacing
				var lp := middle + away * (half + off) + tangent * along
				var cl := rivers.clearance(lp)
				if cl < BANK_NEAR_KM * 0.7 or cl > BANK_FAR_KM + 0.1:
					continue   # on the water, or the bend carried it off the bank
				var wp := rivers.dir_of(lp) * at.length()
				var kind_r := _hs(key, gx, gy, 65 + b * 5)
				var yaw_b := _hs(key, gx, gy, 67 + b * 5) * TAU
				var sd := _hs(key, gx, gy, 69 + b * 5)
				if wetbank and cl < 0.34 and kind_r < 0.38:
					var rv := _variant(vmap, "reeds", "cattail" if gk == GroundKind.PEAT else ("rushes" if biome in [3, 4, 5] else "reeds"), kind_r)
					if rv != "":
						_add(items, "reeds/" + rv, wp, unit * lerpf(0.9, 1.5, sd), yaw_b, cell, biome, sd, SWAY, 0.08)
				else:
					var sv := _variant(vmap, "bank_stones", "pebbles" if cl < 0.2 else ("cobbles" if kind_r < 0.82 else "boulders"), kind_r)
					if sv != "":
						_add(items, "bank_stones/" + sv, wp, unit * lerpf(0.8, 1.5, sd), yaw_b, cell, biome, sd, 0, 0.3)
	_finish(job, items)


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
	var tile: Dictionary = job.sim.scenery_fit_tile(job.center, job.patch_km, job.exaggeration,
		job.sea_m, DRY_MIN_M, job.planet_km, _fit_meta.models, _fit_meta.positions, _fit_meta.sizes,
		_fit_meta.broad, _fit_meta.reeds, items)
	split_species(tile["items"])
	tile.centre = job.centre
	tile.geo = job.geo
	_lock.lock()
	_done[job.key] = tile
	_lock.unlock()


# Keep the fitted tile so removing a village opens the space again.
func _tile_for_draw(tile: Dictionary) -> Dictionary:
	if tile.has("draw") and tile.draw_revision == _clearance_seen:
		return tile.draw
	var draw: Dictionary = main.sim.scenery_filter_clearances(tile.bounds, _fit_meta.models,
		_fit_meta.positions, _fit_meta.sizes, tile.items)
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
		if t["geo"] != _geo_key:
			continue
		_tile_serial += 1
		t["id"] = _tile_serial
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
					bufs[mk] = [[], [], tile_bounds, true]
				else:
					bufs[mk][2] = (bufs[mk][2] as AABB).merge(tile_bounds)
				var thin: bool = band == 2 and (bands & FAR_TILE) != 0 and (t["far"] as Dictionary).has(item)
				bufs[mk][0].append(t["far"][item] if thin else t["items"][item])
				bufs[mk][1].append(t["id"] * 2 + (1 if thin else 0))
	_rb["i"] = i
	if i >= keys.size():
		for mk in _mmi:
			var e: Array = bufs.get(mk, [[], [], AABB(), false])
			var sig_mk := "%d:%d" % [hash(e[1]), (e[1] as Array).size()]
			if _up.get("mk", "") == mk:
				_up = {}   # a join under way holds the old tiles
			if sig_mk == _mk_sig.get(mk, "-"):
				_uploads.erase(mk)
				continue  # the same tiles at the same band: the buffer stands
			_uploads[mk] = [sig_mk, e[0], e[2], e[3]]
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
			_up = {"mk": mk, "sig": upload[0], "parts": upload[1], "bounds": upload[2], "has_bounds": upload[3], "i": 0, "b": PackedFloat32Array()}
		var parts: Array = _up["parts"]
		var b: PackedFloat32Array = _up["b"]   # (packed arrays copy on access: join into a local)
		var i: int = _up["i"]
		while i < parts.size() and Time.get_ticks_usec() - ts < UPLOAD_US:
			b.append_array(parts[i])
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
		if count > 0:
			mm.buffer = b
			if bool(_up["has_bounds"]):
				mmi.custom_aabb = (_up["bounds"] as AABB).grow(0.002)
		# Hide empty MultiMeshes so culling never pays a draw call for an unused variant/LOD.
		mmi.visible = count > 0
		_up = {}
	main._prof("scenery_upload", ts)
