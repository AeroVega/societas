# Sprint 13: the places the people made, close up and regional, drawn with
# the scenery models (game/assets/art). Every model here stands for state the
# snapshot carries, or dresses it without claiming more:
#
# Signals (bound to state, as true as the snapshot):
# - Settlement level governs civic buildings. The number of homes grows with
#   population. Granaries and pens reflect what people grow and keep.
# - Lights at night only where people live; an amber roof where the year
#   ahead looks thin, red and breathing where they are hungry (the shader
#   reads each village's outlook from a small texture by its id, so a change
#   of outlook does not lay the village out again); huts, granaries and pens
#   worn where the stores are nearly gone.
# - Crops, enclosure walls and irrigation are painted by farmland.gdshaderinc.
# - A harbour with open sea trade has boats moored at its jetty, rocking,
#   with goods on the quay; a harbour without (idle, or its crossing closed
#   by storms) has its boats drawn up on the shore, still.
# - Open land routes are laid as roads: a beaten track, or paved where a
#   people built a road (the roads capability, Society::roads), each way
#   once however many routes share it (the coloured
#   line and its moving goods stay the trade's own mark; the road says only
#   that the way is used).
# - Built From Every Age: the era a place's practices, life way and size show
#   (era_of) and the purposes it has reached (signature_purposes) choose a share
#   of its homes and one structure a purpose beyond them from the structures
#   library (StructureCatalogue), in the traditions its land calls for.
# - Ruins That Remain: every mark is a place someone left or burned, drawn as what it has become
#   by the years the simulation gives it. Its houses (as many as it had, up to eight, laid out
#   like a village of its size) are the models of the people's wall material (timber, daub, mud
#   brick, stone) at its stage: fresh and roofless (charred if it burned), weathered, overgrown,
#   a low mound, then a faint trace that shrinks to nothing; within a stage the shader settles and
#   greys the model, so a stage runs into the next. The cause leaves its piece while the houses
#   stand: scorch and breach where fire took it, silt and a watermark on the river side where a
#   flood did (away from where the village moved), the emptied granary after a raid. What outlasts
#   houses is drawn by the works' own, slower stage and thins and flattens as it goes: a road bed
#   a few lengths toward the nearest living place or other ruin, field banks, terrace banks, canal
#   beds, landing posts at the water (or a dry landing where none is), the collapsed courses of a stone ring wall (a rotted palisade leaves nothing).
#   A ruin keeps its people's wall colour. A living place on or beside a ruin's cell does not hide it:
#   the old footings are set outside the town's ring and fields (away from the side a flooded village
#   moved to), so both show. Each ruin is its own layout slot, so one ageing lays out only itself.
# Scenery (decoration that claims nothing): baskets, rope coils and
# woodpiles; drystone field walls, and terraces where the land is high;
# the jetty's posts.
#
# Everything is grouped in chunks (a village and its land, a harbour, about
# 40 km of road). Each instance draws at LOD0, at LOD1
# or not at all by its own distance from the camera (the shader's lod_near
# and lod_far); only the chunks near the camera are in the LOD0 buffers.
# The layout and the uploads run a little a frame: a long frame lets the GPU
# lower its clock, and the frames after it pay for that.
class_name PlacesView
extends Node3D

const TIERS := {
	"landmark":      [ 10.0,  75.0,  2.0, 12.0, 15.0],
	"building":      [  6.0,  42.0,  1.2,  8.0, 10.0],
	"ruin":          [  6.0,  42.0,  1.2,  8.0, 10.0],
	"field":         [  6.0,  42.0,  1.2,  8.0, 10.0],
	"road":          [ 10.0, 290.0,  2.0, 20.0, 30.0],
	"boats_harbour": [  6.0,  45.0,  1.2,  8.0, 10.0],
	"prop_mid":      [  3.0,  20.0,  0.6,  4.0,  5.0],
	"prop_fine":     [  1.5,  10.0,  0.3,  2.0,  2.5],
	"near":          [  1.6,  34.0,  0.3,  6.0,  8.0],   # the near layer (TownDresser.lay_near): a roof there is a pixel at 13 km
	"near_low":      [  0.7,  10.0,  0.15, 2.0,  2.5],   # and what stands no higher than a person: two pixels at 0.6 km
}
# The near layer: every home, garden and wall of the places within NEAR_LAYER_KM of the ground under the
# camera, while it is lower than NEAR_LAYER_ALT_KM; kept until NEAR_LAYER_KEEP times that far.
const NEAR_MARK := "+"              # its models' keys, so they have buffers and distances of their own
const NEAR_LAYER_KM := 32.0
const NEAR_LAYER_ALT_KM := 30.0
const NEAR_LAYER_KEEP := 1.25
const NEAR_LAYER_MOVE_KM := 3.0     # the camera moves this far before the places round it are looked up again
const NEAR_CHUNK_M := 300.0
const NEAR_SCAN_KM := 1.0           # and this far before its chunks are sorted by distance again
const NEAR_LOW := ["+closes/", "+cargo/", "+people/", "+stalls/", "+town_props/", "+farmyard/woodpile", "+farmyard/hives", "+farmyard/trough", "+farmyard/rick"]
const NEAR_FAMILIES := ["hut", "town_house", "quarters", "commons", "granary", "livestock_pen", "town_props", "workshop", "seats",
	"ruins", "dwellings", "farmsteads", "industry", "cargo", "people", "defences", "forts", "plinth", "dock", "boats", "harbour_props",
	"homestead", "farmyard", "closes", "waterfront", "stalls", "works"]
const SOLID_STEP_KM := 0.1          # the clearance grid buildings are placed on
const ROAD_STEP_KM := 1.5           # and the one roads, whose pieces are long, are held against
const NEAR_IN := 1.05               # a chunk joins the near buffers inside this many times its LOD0 distance
const NEAR_OUT := 1.12              # and leaves them beyond this
const ROAD_HANDOFF_MIN_KM := 195.0
const ROAD_HANDOFF_MAX_KM := 290.0
const UPLOAD_US := 1200             # live buffer upload budget a frame (µs)
const UPLOAD_US_INIT := 1500        # initial load buffer upload budget (µs)
const ROAD_CHUNK_KM := 40.0         # roads are grouped in chunks of about this size
# Longest shader band ends at 850 km. Leave space for model offsets and
# camera movement before shifting the working set (including while paused).
const DETAIL_KM := 1000.0
const RECENTER_KM := 220.0
const ROAD_DETAIL_KM := 650.0
const SYNC_S := 4.0                 # while time runs, the layout follows the snapshot at most this often
# Keep the layout worker interruptible on a world change. Publish nearby
# chunks during a large initial build instead of waiting for the last road.
const BATCH_US := 90000
const PUBLISH_MS := 3200
const NEAR_PUBLISH_MS := 500
# Existing street plans use 0.12 layout units per metre. Convert offsets
# separately from mesh dimensions, including the pitch of adjoining walls.
const PLAN_PER_M := 0.12
const PLACE_SCALE := SceneryAssets.KM_PER_M / PLAN_PER_M
const DRY_MIN_M := 1.5              # land is where the drawn ground stands this far above the sea
const ROW_CLAIM := 0.5             # the share of its world box a street home claims (see _on_land)
const TREE_SINK_M := 0.3            # a tree's origin below the ground, in model metres (SceneryView._add's sink)
# Close up the relief is drawn exaggerated, and a model stands on the land as drawn. Nothing but a tree
# stands where the drawn ground under it climbs more than MAX_GRADE (rise over its footprint's diagonal;
# sim_places_view.cpp's kSiteMaxGrade keeps whole yards to it too). A building is then made level: its
# floor at the uphill ground, PLINTH_TOP_M into it, on a plinth of packed earth that reaches PLINTH_FOOT_M
# below the downhill ground, so the plinth is never taller than a tenth of the building is long.
const MAX_GRADE := 0.10
const PLINTH_MAX_GRADE := 0.28      # levelled buildings sit on a packed-earth terrace plinth, so they survive valley slopes
const PLINTH_TOP_M := 0.05
const PLINTH_FOOT_M := 0.35
const PLINTH_KEY := "plinth/earth"
# The buildings to level: a model of these families at least PLINTH_MIN_H tall whose base fills
# PLINTH_COVER of its footprint (walls all round: not a threshing floor, a fence or a stone ring).
const PLINTH_FAMILIES := ["hut", "quarters", "commons", "town_house", "homestead", "farmyard", "granary", "warehouse", "hall", "seats",
	"dwellings", "farmsteads", "commerce", "industry", "care", "civic", "culture", "manufacture"]
const PLINTH_MIN_H := 2.0
const SHELTERS := ["dwellings/brush_shelter", "dwellings/bark_lean_to", "early/banked"]
# Layouts that lie on or are dug into the ground, whatever their props: never put on a plinth.
const PLINTH_NEVER := ["culture/amphitheatre", "culture/ball_court", "culture/dance_ground", "culture/stadium",
	"civic/council_fire", "commerce/trading_ground", "commerce/market_stalls", "seats/council_ring",
	"dwellings/cliff_dwelling", "dwellings/dugout", "dwellings/pit_house", "dwellings/rock_shelter",
	"dwellings/windbreak_camp", "dwellings/nomad_camp", "dwellings/tipi_camp", "dwellings/grass_huts",
	"farmsteads/earth_ovens", "farmsteads/grain_pits", "farmsteads/shell_midden", "farmsteads/terraced_paddies",
	"farmsteads/threshing_floor", "farmsteads/apiary", "industry/adit_mine", "industry/ochre_pit",
	"industry/hide_frames", "industry/solar_array", "industry/salt_works",
	"farmyard/cart_shed", "farmyard/hay_barn", "farmyard/rick_round", "farmyard/rick_long"]
const RIGID_RELIEF := 0.35          # what isn't levelled is set into the slope: buried uphill at most this share of its height

const INHABITED := 1
const LEAN := 2
const HUNGRY := 4
const BURNED := 8
const ABANDONED := 16
const BOB := 64
const SWAY := 128
const SPIN := 512                   # a mill's wheel or sails, turning about the hub the vertex names
const SMOKE := 1024                 # a lit kiln's puffs, rising
const FOOD := 2048                  # a village building: its food outlook is read from village_food by its group id (the seed's integer part)
const LANTERN := 4096               # ambient street / quay lantern glow
const STYLED := 262144              # the seed's integer part is a people id: the shader gives the item that people's colours (kinds 1 and 3)
const PEOPLE_ID_MOD := 1024         # (people ids wrap here, as people_look.gd's texture does)
const FOOD_W := 256                 # village_food is FOOD_W x FOOD_W, one texel a group id
const HEARTH := 16384             # the opening's hearths (kind 6 only); its own bit, not LANTERN's
const WALK := 8192                 # the opening's provisioning trips (kind 6 only)
const CAMP_STORE := 6.2 * PLAN_PER_M

enum Home { BAND = 1, CAMP = 2, VILLAGE = 3 }
enum Provision { NONE, GATHERED, FISHED, HERDED, STORED, RECOVERED }
const GOOD_IMPORT_KEYS := {3: "cargo/salt_import", 4: "cargo/timber_import", 5: "cargo/fiber_import"}

const HUTS := [1, 3, 6, 10]

# A Wider World: the biomes (climate.h) that call for their own homes and craft.
const COLD_BIOMES := [3, 4, 5]          # tundra, boreal forest, cold desert: pit houses, sledges
const WET_BIOMES := [9, 14]             # temperate and tropical rainforest: stilt huts
const TROPICAL_BIOMES := [12, 13, 14]   # savanna, seasonal and tropical forest: outrigger canoes
const ARID_BIOMES := [5, 6, 10, 11]     # the deserts and shrubland: reed boats

# The playtest audit's log of placements: when `log_placements` is on, _append measures how far each
# model's stored origin (float32, about its chunk's centre) sits from the origin meant in doubles
# (SimCore.placement_rounding, on the ground of its own layout) and records it by family key: [key,
# radial m, whole distance m, direction, lift, origin, chunk centre], so the audit can ask again on the
# ground drawn later.
static var log_placements := false
static var placement_log: Array = []
static var refused_log: Array = []   # what the ground turned away in the same time: [key, why, direction]
static var _log_lock := Mutex.new()
var main: Node
var view: Node                      # the society view
var _mmi := {}                      # "<family>/<variant>/<LOD>" -> MultiMeshInstance3D
var _chunks: Array = []             # [{centre: Vector3, items: {"family/variant": PackedFloat32Array}, road: bool}]
var _ms := 0
var _focus := Vector3.ZERO
var _layout_due := {}
var _near := {}                     # chunk id -> true: the chunks in the near (LOD0) buffers
var _centres := PackedVector3Array()
var _radii := PackedFloat32Array()
var _tier_masks := PackedInt32Array()
var _tier_bit := {}
var _key_to_id := {}                # base item key -> dense integer id for C++ PlaceBandIndex
var _id_to_key := PackedStringArray()
var _id_to_lod0_mk := PackedStringArray()
var _id_to_lod1_mk := PackedStringArray()
var _key_tier_bits := PackedInt32Array()
var _mid := {}                      # chunk ids in the padded view for LOD1
var _by_key := {}                   # "family/variant" -> PackedInt32Array of visible chunk indices (LOD1)
var _near_by_key := {}              # and the near chunk indices (for LOD0 buffers)
var _pending: Array = []            # mesh keys still to upload after a layout
var _pending_set := {}              # O(1) membership for _pending
const FAR_ROAD_BUCKETS := 32
const NEAR_ROAD_BUCKETS := 16
var _pending_far_road_buckets: Array = []   # queued [bucket_idx, arrays, sig, aabb] for sliced far-road uploads
var _far_road_buckets: Array[MeshInstance3D] = []
var _far_road_sigs := PackedStringArray()
var _pending_near_road_buckets: Array = []  # queued [bucket_idx, PackedInt32Array, sig] for sliced near-road rebuilds
var _near_road_buckets: Array[MeshInstance3D] = []
var _near_road_sigs := PackedStringArray()
var _empty_sig := ""                # cached signature for empty chunk list
var _model_bounds := {}             # base model key -> bounds shared by both levels of detail
var _feet := {}                     # base model key of a building to level -> [its base's footprint (Rect2, x and z), its lowest y]
var _tier_lod0_nodes := {}          # tier name -> Array[MultiMeshInstance3D] (LOD0)
var _tier_lod1_nodes := {}          # tier name -> Array[MultiMeshInstance3D] (LOD1)
var _shadow_lod0_nodes: Array[MultiMeshInstance3D] = []
var _shadows_low_alt := true
var _initial_upload := false
var _min_town_d := 0.0
var _min_road_d := 0.0
var _biomes := PackedByteArray()    # texture B, fetched again when the ground changes
var _biomes_geo := ""
var _solids: AssetClearance
var _structure_solids: AssetClearance
var clearance_serial := 0
var _upgraded_l6_set := {}
var _road_solids: AssetClearance
var _solid_dirty := false
var _last_solid_sig := ""
var _range_radius := -1.0
var _range_quality := -1
var _scan_ms := 0
var _scan_eye := Vector3.ZERO
var _scan_forward := Vector3.ZERO
var _scan_planes: Array[Plane] = []
var _planet_km := 6371.0
var _far_roads_dirty := false
var _far_roads: MeshInstance3D
var _far_road_mat: ShaderMaterial
var _near_roads: MeshInstance3D
var _near_road_mat: ShaderMaterial
var _near_roads_sig := ""
var _slots := {}                    # completed chunks by slot
var _jobs: Array = []               # slots to lay out again: [slot, sig, kind, data, distance, ...]
var _task := -1
var _release_task := -1
var _built := 0
var _publish_at := 0
var _published_ms := 0
var _new_chunks := {}
var _new_ruins := {}
var _ports := {}
var _port_layouts := {}
var _published := {}
var _ctx := {}                      # the snapshot's pieces the jobs use
var _chunks_dirty := false
var _serial := 0
var _mk_sig := {}                   # mesh key -> the chunks its buffer holds
# Chunks store their models about their centre (exact in float32); each mesh's node stands at this
# draw anchor near the floating origin, the chunks shifted to it as they're joined (SceneryView.REANCHOR).
var _draw_at := Vector3.ZERO
var enabled := true
var instances_drawn := 0
var ruin_sites := {}                # ruin_key -> where its models stand (beside a living place, not under it), for the pointer
var ruin_serial := 0                # changes whenever ruin_sites does
var harbours := {}                  # group id -> "busy" | "idle" (for captures and checks)
var _due := {}                      # the latest snapshot, checked on the frame after it arrived
var _food_img: Image
var _food_tex: ImageTexture
var _near_slots := {}               # "n<group>_<k>" -> signature: the places whose near layer is laid out or on its way
var _near_focus := Vector3.ZERO     # where the places round the camera were last looked up
var _near_scan := Vector3.ZERO
var _town_ways := {}                # group id -> [its site, its street corners (directions), its landing (or ZERO), the way to its water]
# Accepted shelters only. Publish alongside their chunks, never read the worker's list from the camera.
var _camp_sites := {}
var camp_sites := {}
var _village_layouts := {}          # group id -> village layout anchor dictionary
var _harbour_layouts := {}          # group id -> harbour layout anchor dictionary
var town_layouts := {}              # merged group id -> complete town + port layout for TownActivityView
var layouts_serial := 0
var _farms_sync_needed := false


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "Places"
	SceneryAssets.load_all()
	StructureCatalogue.load_catalogue()
	var built := SceneryAssets.material(main, 1)
	_food_img = Image.create(FOOD_W, FOOD_W, false, Image.FORMAT_R8)
	_food_tex = ImageTexture.create_from_image(_food_img)
	built.set_shader_parameter("village_food", _food_tex)
	var roads := SceneryAssets.material(main, 2)
	var stone := SceneryAssets.material(main, 3)
	# Peoples You Can Tell Apart: each people's colours (view.people_look keeps the textures up to date).
	for m in [built, stone]:
		m.set_shader_parameter("village_people", view.people_look.village_people)
		m.set_shader_parameter("people_look", view.people_look.people_look)
	var moored := SceneryAssets.material(main, 4)
	var made := 0
	for key in SceneryAssets.keys():
		made += 1
		if made % 48 == 0:
			await main.step()
		var fam: String = SceneryAssets.whole(key).get_slice("/", 0)
		if key.ends_with("CARD") or fam == "boulders":
			continue
		var mat: ShaderMaterial = stone
		if fam in ["hut", "hall", "granary", "warehouse", "town_house", "homestead", "farmyard", "closes", "waterfront", "quarters", "commons", "workshop", "seats"] \
				or StructureCatalogue.FAMILIES.has(fam):
			mat = built
		elif fam.begins_with("tree_") or SceneryAssets.leafy(fam):
			mat = SceneryAssets.plant_material(main, fam)
		elif fam == "ways" and not key.begins_with("ways/bridge/"):
			mat = roads
		elif fam == "boats":
			mat = moored
		elif fam == "early":
			mat = SceneryAssets.material(main, 6)
		_make(key, mat)
		if fam in NEAR_FAMILIES or fam.begins_with("tree_"):
			_make(NEAR_MARK + key, mat, SceneryAssets.mesh(key))
	var plinth := _plinth_mesh()
	for lod in ["/LOD0", "/LOD1"]:
		_make(PLINTH_KEY + lod, stone, plinth)
		_make(NEAR_MARK + PLINTH_KEY + lod, stone, plinth)
	_far_road_mat = ShaderMaterial.new()
	_far_road_mat.shader = load("res://assets/shaders/far_road.gdshader")
	_far_road_mat.render_priority = -25   # on the ground: under the air (air_view.gd, -20)
	_far_roads = MeshInstance3D.new()
	_far_roads.name = "FarRoads"
	_far_roads.material_override = _far_road_mat
	_far_roads.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_far_roads.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	_far_roads.visible = true
	add_child(_far_roads)
	_far_road_sigs.resize(FAR_ROAD_BUCKETS)
	_far_road_sigs.fill("")
	_far_road_buckets.clear()
	for bi in FAR_ROAD_BUCKETS:
		var fnode := MeshInstance3D.new()
		fnode.name = "FarRoads_%d" % bi
		fnode.material_override = _far_road_mat
		fnode.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		fnode.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
		fnode.visible = false
		_far_roads.add_child(fnode)
		_far_road_buckets.append(fnode)
	_near_road_mat = ShaderMaterial.new()
	_near_road_mat.shader = load("res://assets/shaders/road.gdshader")
	_near_road_mat.render_priority = -24
	_near_roads = MeshInstance3D.new()
	_near_roads.name = "NearRoads"
	_near_roads.material_override = _near_road_mat
	_near_roads.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_near_roads.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	_near_roads.visible = true
	add_child(_near_roads)
	_near_road_sigs.resize(NEAR_ROAD_BUCKETS)
	_near_road_sigs.fill("")
	_near_road_buckets.clear()
	for bi in NEAR_ROAD_BUCKETS:
		var bnode := MeshInstance3D.new()
		bnode.name = "NearRoads_%d" % bi
		bnode.material_override = _near_road_mat
		bnode.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		bnode.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
		bnode.visible = false
		_near_roads.add_child(bnode)
		_near_road_buckets.append(bnode)
	_empty_sig = str(hash(PackedInt32Array())) + ":0"
	_set_ranges()


func _make(key: String, mat: ShaderMaterial, mesh: Mesh = null) -> void:
	var inst := MultiMeshInstance3D.new()
	inst.name = key.replace("/", "_")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = false
	mm.use_custom_data = true
	mm.mesh = mesh if mesh else SceneryAssets.mesh(key)
	inst.multimesh = mm
	inst.material_override = mat
	inst.visible = false
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	_mmi[key] = inst
	_range_quality = -1
	var base_key := key.substr(0, key.length() - 5)
	var bounds := mm.mesh.get_aabb()
	# A building in a state (torn, mending) claims the ground the whole one does, not what lies about it.
	var near_mark := NEAR_MARK if base_key.begins_with(NEAR_MARK) else ""
	var whole := near_mark + SceneryAssets.whole(base_key.trim_prefix(near_mark))
	if whole != base_key and _model_bounds.has(whole):
		bounds = _model_bounds[whole]
	elif _model_bounds.has(base_key):
		bounds = bounds.merge(_model_bounds[base_key])
	_model_bounds[base_key] = bounds
	var tbit := 1 << TIERS.keys().find(_tier_name(base_key))
	_tier_bit[base_key] = tbit
	if not _key_to_id.has(base_key):
		var kid := _id_to_key.size()
		_key_to_id[base_key] = kid
		_id_to_key.append(base_key)
		_id_to_lod0_mk.append(base_key + "/LOD0")
		_id_to_lod1_mk.append(base_key + "/LOD1")
		_key_tier_bits.append(tbit)
	# The early shelters are shorter than a house but need the same level earth on a slope.
	if whole != base_key:
		if _feet.has(whole):
			_feet[base_key] = _feet[whole]
	elif key.ends_with("LOD0") and (base_key in SHELTERS or (base_key.get_slice("/", 0) in PLINTH_FAMILIES
			and not base_key in PLINTH_NEVER and mm.mesh.get_aabb().size.y >= PLINTH_MIN_H)):
		var feet := _footing(mm.mesh)
		if feet.size() > 0:
			_feet[base_key] = feet
	var tier_name := _tier_name(base_key)
	if key.ends_with("LOD0"):
		if not _tier_lod0_nodes.has(tier_name):
			_tier_lod0_nodes[tier_name] = []
		(_tier_lod0_nodes[tier_name] as Array).append(inst)
	elif key.ends_with("LOD1"):
		if not _tier_lod1_nodes.has(tier_name):
			_tier_lod1_nodes[tier_name] = []
		(_tier_lod1_nodes[tier_name] as Array).append(inst)


static func _tier_name(item_key: String) -> String:
	if item_key.begins_with(NEAR_MARK):
		return "near_low" if NEAR_LOW.any(func(low: String) -> bool: return item_key.begins_with(low)) else "near"
	var fam := SceneryAssets.whole(item_key).get_slice("/", 0)
	if fam == "plinth":
		return "building"
	if fam in ["seats", "hall", "defences", "works", "shrines", "walls", "early", "civic", "faith", "forts", "transport"]:
		return "landmark"
	if StructureCatalogue.FAMILIES.has(fam):
		return "building" if StructureCatalogue.BUILDING_FAMILIES.has(fam) else "landmark"
	if fam == "dock":
		return "prop_mid" if item_key.begins_with("dock/crane") else "landmark"
	if item_key == "commons/hall":
		return "landmark"
	if fam in ["hut", "quarters", "commons", "town_house", "granary", "warehouse", "dwellings", "farmsteads", "commerce", "industry", "care", "culture"]:
		return "building"
	if fam in ["ruins", "abandoned"]:
		return "ruin"
	if fam == "livestock_pen":
		return "field"
	if fam == "ways":
		return "road"
	if fam in ["boats", "river_craft"]:
		return "boats_harbour"
	if fam in ["workshop", "cargo", "harbour_props"]:
		return "prop_mid"
	if fam in ["town_props", "people", "vehicles", "stalls"]:
		return "prop_fine"
	return "building"


func _exit_tree() -> void:
	_join_batch(true)
	_join_release()


func _join_release() -> void:
	if _release_task >= 0:
		WorkerThreadPool.wait_for_task_completion(_release_task)
		_release_task = -1


static func _release_layout(retired: Array) -> void:
	retired.clear()


# Only clear and teardown discard every partial result. Normal publication
# always consumes a complete batch. Join before resetting the native mirrors.
func _interrupted() -> bool:
	return _ctx.sim.place_layout_cancelled()


func _join_batch(discard := false) -> void:
	if _task >= 0:
		if discard:
			# One latched signal reaches both the script and parallel native plans.
			main.sim.set_place_layout_cancelled(true)
		WorkerThreadPool.wait_for_task_completion(_task)
		if discard:
			main.sim.set_place_layout_cancelled(false)
		_task = -1


func _retire_on_worker(items: Array) -> void:
	if items.is_empty():
		return
	if _release_task >= 0:
		WorkerThreadPool.wait_for_task_completion(_release_task)
		_release_task = -1
	_release_task = WorkerThreadPool.add_task(_release_layout.bind(items), false, "release old place layout")


func clear() -> void:
	var started := Time.get_ticks_usec()
	_join_batch(true)
	main._prof("places_join", started)
	# Retain the outgoing CPU buffers until all live references below have
	# been reset. Releasing the last references can take a whole frame.
	# Keep at most one retired layout and never pass scene or GPU objects.
	var retired := []
	if not _slots.is_empty() or not _jobs.is_empty():
		_join_release()
		retired = [_slots, _solids, _structure_solids, _road_solids, _village_layouts,
			_jobs, _ctx.get("activity"), _new_chunks, _published]
	_new_chunks = {}
	_new_ruins.clear()
	_ports.clear()
	_port_layouts.clear()
	_published = {}
	_chunks_dirty = false
	_focus = Vector3.ZERO
	_layout_due = {}
	main.sim.places_reset_diff()
	main.sim.reset_place_band_sigs(true)
	clearance_serial += 1
	main.sim.sync_solid_clearance(clearance_serial, 6.0 / _planet_km, PackedVector3Array(), PackedVector3Array())
	main.sim.sync_road_clearance(clearance_serial, 6.0 / _planet_km, PackedVector3Array(), PackedVector3Array())
	_last_solid_sig = ""
	_farms_sync_needed = false
	_chunks.clear()
	_centres = PackedVector3Array()
	_radii = PackedFloat32Array()
	_tier_masks = PackedInt32Array()
	_scan_eye = Vector3.ZERO
	_scan_forward = Vector3.ZERO
	_slots = {}
	_jobs = []
	_ctx = {}
	_due = {}
	_near.clear()
	_mid.clear()
	_by_key.clear()
	_near_by_key.clear()
	_pending.clear()
	_pending_set.clear()
	_pending_far_road_buckets.clear()
	_pending_near_road_buckets.clear()
	_initial_upload = false
	_biomes_geo = ""
	_far_roads_dirty = false
	for fnode in _far_road_buckets:
		fnode.mesh = null
		fnode.visible = false
	_far_road_sigs.fill("")
	for bnode in _near_road_buckets:
		bnode.mesh = null
		bnode.visible = false
	_near_road_sigs.fill("")
	_near_roads_sig = ""
	_mk_sig.clear()
	harbours.clear()
	ruin_sites.clear()
	ruin_serial += 1
	_upgraded_l6_set.clear()
	_solids = null
	_structure_solids = null
	_road_solids = null
	_solid_dirty = false
	_camp_sites = {}
	camp_sites = {}
	_village_layouts = {}
	_near_slots.clear()
	_near_focus = Vector3.ZERO
	_town_ways.clear()
	_harbour_layouts.clear()
	town_layouts.clear()
	layouts_serial += 1
	if not retired.is_empty():
		_release_task = WorkerThreadPool.add_task(_release_layout.bind(retired), false, "release old place layout")
	for k in _mmi:
		var inst := _mmi[k] as MultiMeshInstance3D
		inst.multimesh.instance_count = 0
		inst.visible = false
	instances_drawn = 0
	main._prof("places_clear", started)


func forget_layout() -> void:
	_focus = Vector3.ZERO


func active() -> bool:
	return enabled and main.region_view.close


# --- Layout (with the snapshot) -------------------------------------------------------

# Takes the snapshot; the work runs on the frames after it (_process), since
# the frame a snapshot arrives on is already the heaviest of all.
func sync(state: Dictionary) -> void:
	if not active():
		if _task >= 0 or not _slots.is_empty() or not _jobs.is_empty() or not _due.is_empty():
			clear()
		return
	_due = state


func _geo(so: Dictionary) -> String:
	# The planet's Otherworld key too: a planet turning strange (or Earth-like again) rebuilds its villages.
	return "%.3f|%d|%d|%d|%s" % [main.globe.exaggeration_now, main.region_view.side,
		int(so.get("land_serial", 0)), view.river_geometry_serial, Otherworld.key(Otherworld.profile(main.state))]


static func _pop_tier(g: Dictionary) -> int:
	var pop := float(g.get("population", 50.0))
	return 3 if pop >= 900.0 else (2 if pop >= 380.0 else (1 if pop >= 160.0 else 0))


# Population grows the built-up footprint beyond the base homes for each tier.
static func residential_count(g: Dictionary) -> int:
	var tier := maxi(clampi(int(g.get("level", 2)), 0, 5), _pop_tier(g))
	var population := maxf(float(g.get("population", 50.0)), 950.0)
	var extra := mini(15, floori(log(population / 950.0) * 5.5))
	return maxi(1, HOMES_BASE[tier] + extra - int(g.get("way", 0) == 0))


# Homes a settlement's own cell holds by rank (Farmsteads .. Great city). Must match residential_count_of
# in sim/bindings/sim_places_view.cpp. The ring layout stops at a town's size; cities and great cities
# pack the extra homes into more lanes at the built site.
const HOMES_BASE := [1, 4, 7, 11, 15, 19]


# Build up the inner streets first. Use the same population buckets as
# residential_count and SimCore::places_diff so growth and depopulation update together.
static func quarter_plan(pop_tier: int, plots: int, k: int) -> String:
	if pop_tier < 2:
		return ""
	if pop_tier == 2:
		return "row" if k % 4 == 0 else ""
	if k == 1 or (k == 7 and plots >= 17):
		return "arcade"
	if k % 4 == 2:
		return "court"
	return "row" if k % 4 == 0 or (plots >= 14 and k % 4 == 3) else ""


# A Wider World: how much craft a village shows, 0 (simple) to 2 (skilled), from what the core
# already says of it: the practices it uses, how its people decide (bands, elders, chiefs) and
# its settlement level. All three are in the village's layout signature (SimCore::places_diff),
# so a change of tier lays the village out again.
static func craft_tier(g: Dictionary) -> int:
	var used := int(g.get("practices", 0))
	var score := int(g.get("polity", 0)) + clampi(int(g.get("level", 2)), 0, 4) - 1
	for p in 5:
		score += (used >> p) & 1
	return 0 if score <= 1 else (2 if score >= 5 else 1)


# The home a village's craft and land call for, in place of the one its size chose (the same
# place, so the count of homes doesn't change). Simple villages dig pit houses in the cold and
# raise stilt huts by rivers and in rainforest; skilled ones build two storeys on dressed stone;
# between, some homes are longhouses (not in the crowded rings of the largest towns). `r` is the
# home's own hash, 0..1. The people's roof form is applied after (_form).
static func home_variant(vkey: String, craft: int, home_tier: int, biome: int, on_river: bool, r: float) -> String:
	if vkey == "hut/settled":
		if craft == 0 and biome in COLD_BIOMES and r < 0.7:
			return "hut/pit"
		if craft <= 1 and (on_river or biome in WET_BIOMES) and r < 0.5:
			return "hut/stilt"
		return vkey
	if vkey == "town_house/timber" or vkey == "town_house/cottage" or vkey == "commons/lodge":
		if craft == 2 and r < 0.55:
			return "town_house/two_storey"
		if craft <= 1 and home_tier <= 2 and r < 0.3:
			return "town_house/longhouse"
	return vkey


# Built From Every Age: the age a place's works show (StructureCatalogue's eras), from what it does:
# bands, camps and foragers 0; farmers and herders 1; a town, or copper or bronze worked, 2; iron
# worked, or dressed stone and built roads, 3; a city that works iron, dresses stone and builds roads
# or carts, 4. The simulation has no capability beyond these yet, so the later eras' structures
# wait for it. Read from the practices in use, the life way, the home and the settlement level, all
# in the village's layout signature (SimCore::places_diff), so a change of era lays it out again.
static func era_of(g: Dictionary) -> int:
	var home: int = g.get("home", Home.VILLAGE)
	if home == Home.BAND or home == Home.CAMP or int(g.get("way", 0)) == 0:
		return 0
	var used := int(g.get("practices", 0))
	var level := int(g.get("level", 2))
	var era := 1
	if level >= 3 or used & ((1 << COPPER) | (1 << BRONZE)):
		era = 2
	if used & (1 << IRON) or (used & (1 << MASONRY) and used & (1 << ROADS)):
		era = 3
	if era == 3 and used & (1 << IRON) and used & (1 << MASONRY) and used & ((1 << ROADS) | (1 << WHEEL)) and level >= 4:
		era = 4
	return era


# The economies a place's homes and works serve, by its life way (0 foragers, 1 farmers, 2 herders).
const HOME_ECONOMIES := [["forage", "hunt", "fish"], ["farm", "craft", "trade", "fish"], ["herd", "farm"]]
const WORK_ECONOMIES := [["hunt", "fish", "craft", "forage"], ["farm", "craft"], ["craft", "herd"]]
const FOOD_ECONOMIES := [["forage", "hunt", "fish"], ["farm"], ["herd", "farm"]]
const ERA_HOME_SHARE := 0.35        # of a village's ring homes, the share built as its age builds
const ERA_HOME_MAX_M := 16.0        # an age's home stands in a home's place only if no wider than this
const ERA_HOME_FIT_M := 11.0        # and is scaled to about this across
const WAR_DEAD := 3                 # culture.h Belief kWarDead: a people that honours its war dead keeps a stronghold


# A home of the place's age in place of the one its size chose, for a share of its homes (the same
# place, so the count of homes doesn't change): one of the dwellings its age raised in a tradition its
# land calls for, never from an older age. `r_people` is the people's own hash (so a people's villages
# build alike), `r_home` the home's (whether this one is rebuilt).
static func era_home(vkey: String, era: int, styles: Array, way: int, r_people: float, r_home: float) -> String:
	if r_home >= ERA_HOME_SHARE or vkey not in ["hut/settled", "town_house/timber", "town_house/cottage", "commons/lodge"]:
		return vkey
	var v := StructureCatalogue.pick("home", era, styles, HOME_ECONOMIES[clampi(way, 0, 2)], r_people, false, true, ERA_HOME_MAX_M, era)
	return v if v != "" else vkey


# What a place sets up beyond its homes, one structure a purpose, each [purpose, the economies it
# serves]: a band its work ground; a camp that too and its food store; a village its work and food,
# and as it grows and organizes, its faith, council, trade, care, stronghold and gathering place.
static func signature_purposes(g: Dictionary, era: int) -> Array:
	var home: int = g.get("home", Home.VILLAGE)
	var way := clampi(int(g.get("way", 0)), 0, 2)
	var level := clampi(int(g.get("level", 2)), 0, 5)
	var used := int(g.get("practices", 0))
	var beliefs := int(g.get("beliefs", 0))
	var make: Array = (WORK_ECONOMIES[way] as Array).duplicate()
	if used & (1 << DRYING):
		make.append("fish")
	if int(g.get("stone", 0)) != 0 or used & (1 << MASONRY):
		make.append("mining")
	var out := [["work", make]]
	if home == Home.BAND:
		return out
	out.append(["farm", FOOD_ECONOMIES[way]])
	if home == Home.CAMP:
		return out
	if beliefs != 0 or level >= 2:
		out.append(["faith", ["faith"]])
	if (era == 0 and int(g.get("polity", 0)) >= 1) or level >= 3:
		out.append(["civic", ["rule"]])
	if level >= 3 or (era == 0 and level >= 1):
		out.append(["trade", ["trade"]])
	if level >= 2:
		out.append(["care", ["heal", "learn"]])
	if level >= 1 and (used & (1 << PALISADES) or beliefs & (1 << WAR_DEAD)):
		out.append(["defence", ["war"]])
	if level >= 3 or (era == 0 and level >= 1):
		out.append(["culture", []])
	if level >= 4:
		out.append(["work", make])
	return out


# Built From the Land: the homes a village raises in the way its land and its people build, each
# drawn from a building tradition (societas_art.py), in place of the one its size chose (the same
# place, so the count of homes doesn't change). What the land gives decides the material: felt and
# hide for those who follow their herds or the hunt, earth where the land is dry or the people
# builds in mudbrick, fieldstone where timber is short, timber and thatch in the forests. A share
# of the homes keeps the village's own kind, so a village mixes them. `wall` is the people's wall
# (PeopleLook.Wall), `short_of_timber` the village's own (its "stone"), `way` its LifeWay
# (0 foragers, 2 herders), `r` the home's own hash, 0..1.
static func local_home(vkey: String, craft: int, biome: int, wall: int, short_of_timber: bool, way: int, r: float, used := 0) -> String:
	var hut := vkey == "hut/settled"
	var house := vkey == "town_house/timber" or vkey == "town_house/cottage" or vkey == "commons/lodge"
	if not hut and not house:
		return vkey
	if hut:
		# Felt on the steppe, and wherever herders who felt their wool live outside the tropics.
		if way == 2 and (biome in [5, 7] or (used & (1 << MILK_FELT) and biome not in TROPICAL_BIOMES)) and r < 0.8:
			return "hut/yurt"
		if (way == 0 or way == 2) and biome in [3, 4] and r < 0.75:
			return "hut/hide_tent"       # hide in the north, for hunters and reindeer herders
		if way == 0 and biome == 7 and r < 0.6:
			return "hut/hide_tent"       # and on the plains, for hunters
	if (biome in ARID_BIOMES or wall == PeopleLook.Wall.MUDBRICK) and biome not in [9, 13, 14]:
		if hut:
			return "hut/earth_dome" if r < 0.5 else vkey
		if craft == 2 and r < 0.6:
			return "town_house/windcatcher" if biome in [5, 6, 10] else "town_house/sahel"
		return "town_house/adobe" if r < 0.7 else vkey
	if (short_of_timber or wall == PeopleLook.Wall.STONE) and biome not in TROPICAL_BIOMES:
		if hut:
			return "hut/beehive" if r < 0.55 else vkey
		return "town_house/fieldstone" if craft <= 1 and r < 0.6 else vkey
	match biome:
		12:   # savanna
			if hut:
				return "hut/rondavel" if r < 0.65 else vkey
			return "town_house/sahel" if craft == 2 and r < 0.45 else vkey
		13:   # seasonal forest
			if hut:
				return "hut/rondavel" if r < 0.4 else vkey
			if craft == 2:
				return "town_house/upswept" if r < 0.4 else vkey
			return "town_house/saddle" if r < 0.25 else vkey
		14:   # tropical rainforest: the great communal houses where craft is simple, saddle roofs as it grows
			if hut:
				return vkey
			var communal: float = [0.45, 0.25, 0.0][craft]
			if r < communal:
				return "town_house/maloca"
			return "town_house/saddle" if r < communal + 0.35 else vkey
		9:    # temperate rainforest
			return "town_house/plank" if house and r < 0.7 else vkey
		8:    # temperate forest
			return "town_house/upswept" if house and craft == 2 and r < 0.3 else vkey
	return vkey


# The granary a village keeps its harvest in: a raised barn in the wet tropics, clay bins under
# thatch hats in the dry lands and the savanna, on staddle stones where the craft is skilled.
static func local_granary(craft: int, biome: int, wall: int) -> String:
	if biome in [13, 14]:
		return "granary/rice_barn"
	if biome in ARID_BIOMES or biome == 12 or wall == PeopleLook.Wall.MUDBRICK:
		return "granary/mud_hat"
	return "granary/staddle" if craft == 2 else "granary/settled"


# Livestock: the herd a village keeps, by its land (each a pen with its herd in it, societas_art.py
# "Livestock", in place of the plain pen, so the count of pens doesn't change): reindeer in the
# north, two-humped camels in the cold deserts and dromedaries in the hot, horses, cattle and sheep
# on the grasslands, goats in the dry hills, zebu in thorn kraals on the savanna, water buffalo and
# pigs in the wet tropics, cattle, pigs and sheep in the forests; on high ground, yaks in the cold
# and llamas in the warm. Per biome, [herd, the draw's upper bound] in order.
const HERD_MIX := {
	3: [["reindeer", 1.0]],
	4: [["reindeer", 0.6], ["cattle", 0.8], ["horses", 1.0]],
	5: [["bactrians", 0.55], ["sheep", 0.8], ["horses", 1.0]],
	6: [["goats", 0.4], ["sheep", 0.75], ["bactrians", 1.0]],
	7: [["horses", 0.35], ["cattle", 0.65], ["sheep", 1.0]],
	8: [["cattle", 0.45], ["pigs", 0.7], ["sheep", 1.0]],
	9: [["sheep", 0.4], ["cattle", 0.75], ["pigs", 1.0]],
	10: [["camels", 0.6], ["goats", 1.0]],
	11: [["goats", 0.45], ["sheep", 0.75], ["cattle", 1.0]],
	12: [["zebu", 0.65], ["goats", 1.0]],
	13: [["buffalo", 0.45], ["zebu", 0.75], ["pigs", 1.0]],
	14: [["pigs", 0.5], ["buffalo", 1.0]],
}
const HIGH_HERDS := {3: "yak", 4: "yak", 5: "yak", 7: "yak", 8: "yak", 6: "llamas", 10: "llamas", 11: "llamas", 12: "llamas", 13: "llamas"}
const HIGH_GROUND := 900.0     # metres: a village above it keeps the high ground's herd (as its fields terrace)
const FARM_FOWL := 0.4         # of a farming village's pen, the share that keeps geese

# Living Resources: the herd a village keeps is one of the kinds it holds (sim/living.h: 4 the
# hill flock, 5 the great grazer, 6 the cold-country herd), shown as the Earth animals nearest
# its role on that land. Per kind, per biome, [animal, the draw's upper bound] (-1: any other
# biome); on high ground the cold-country herd is yaks in the cold and llamas in the warm.
const KIND_HERDS := {
	4: {6: [["goats", 0.6], ["sheep", 1.0]], 10: [["goats", 1.0]], 11: [["goats", 0.6], ["sheep", 1.0]],
		12: [["goats", 1.0]], 13: [["goats", 1.0]], 14: [["goats", 1.0]], -1: [["sheep", 0.7], ["goats", 1.0]]},
	5: {12: [["zebu", 1.0]], 13: [["zebu", 0.5], ["buffalo", 1.0]], 14: [["buffalo", 1.0]], -1: [["cattle", 1.0]]},
	6: {5: [["bactrians", 1.0]], 6: [["bactrians", 1.0]], 10: [["camels", 1.0]], 11: [["llamas", 1.0]],
		12: [["camels", 0.5], ["llamas", 1.0]], 13: [["llamas", 1.0]], 14: [["llamas", 1.0]], -1: [["reindeer", 1.0]]},
}
const YAK_BIOMES := [3, 4, 5, 6, 7, 8, 9]  # where the cold-country herd on high ground is yaks (llamas elsewhere)


# The animals in a pen of the herd kind `herd` (4 to 6) on a biome and height `h`; `r` the pen's hash, 0..1.
static func kind_pen(herd: int, biome: int, h: float, r: float) -> String:
	if herd == 6 and h > HIGH_GROUND:
		return "livestock_pen/" + ("yak" if biome in YAK_BIOMES else "llamas")
	var mix: Dictionary = KIND_HERDS[herd]
	for entry in mix.get(biome, mix[-1]):
		if r < float(entry[1]):
			return "livestock_pen/" + String(entry[0])
	return "livestock_pen/settled"


# The pen for a village's LifeWay `way` (2 herders), biome and height `h`; `r` the pen's hash, 0..1.
# `herd`: the herd kind it keeps (Living Resources: 4 to 6; -1 none, so a farm keeps only fowl;
# -2 not known, so the land's mix).
static func local_pen(way: int, biome: int, h: float, r: float, herd: int = -2) -> String:
	if way != 2:
		if r < FARM_FOWL or herd == -1:
			return "livestock_pen/geese"
		r = (r - FARM_FOWL) / (1.0 - FARM_FOWL)
	if KIND_HERDS.has(herd):
		return kind_pen(herd, biome, h, r)
	if herd == -1:
		return "livestock_pen/settled"
	if h > HIGH_GROUND and HIGH_HERDS.has(biome) and r < 0.7:
		return "livestock_pen/" + String(HIGH_HERDS[biome])
	for entry in HERD_MIX.get(biome, []):
		if r < float(entry[1]):
			return "livestock_pen/" + String(entry[0])
	return "livestock_pen/settled"


# A home's scale (of the unit) by its model, low and high, for the homes whose size differs from
# the one they replace: so each covers about the same ground.
const HOME_SCALE := {
	"town_house/longhouse": [0.74, 0.82], "town_house/two_storey": [0.84, 0.94],
	"hut/earth_dome": [0.88, 1.0], "hut/rondavel": [0.9, 1.04], "hut/yurt": [0.88, 1.0], "hut/hide_tent": [0.92, 1.06],
	"hut/beehive": [0.9, 1.04], "town_house/adobe": [0.82, 0.92], "town_house/sahel": [0.82, 0.92],
	"town_house/windcatcher": [0.82, 0.92], "town_house/plank": [0.74, 0.82], "town_house/upswept": [0.76, 0.84],
	"town_house/saddle": [0.78, 0.86], "town_house/maloca": [0.6, 0.66], "town_house/fieldstone": [0.86, 0.96],
}
const BOAT_SCALE := {"boats/cog": 0.7, "boats/dhow": 0.8, "boats/junk": 0.75, "boats/disc_raft": 1.3}


# Otherworlds: on a planet unlike Earth (otherworld.gd) a share of a village's homes, its granaries
# and its harbour's boats are built the planet's way, in place of the ones chosen above: pods on
# long legs where gravity is light, homes dug in where it is heavy, spheres and sails in thick air,
# packed cells where it is thin, vent mounds in the heat, ribbed and spiral towers in the cold,
# rings and sun-wedges under a sun that never moves. Each biome leads with one, so lands differ.
# `s` and `r` are the item's own hashes, 0..1.
const ODD_HOME_SHARE := 0.55            # of the homes, at full strangeness
const ODD_STORE_SHARE := 0.7
const ODD_BOAT_SHARE := 0.6
const ODD_HOME_SCALE := {
	"hut/stilt_pod": [0.75, 0.85], "hut/sunken": [0.62, 0.7], "hut/orb": [0.72, 0.8], "hut/shell": [0.85, 0.95],
	"hut/ribcage": [0.95, 1.05], "hut/ring": [0.62, 0.7],
	"town_house/disc_stack": [0.7, 0.78], "town_house/buttress_dome": [0.5, 0.55], "town_house/membrane": [0.66, 0.72],
	"town_house/chimney_mound": [0.86, 0.94], "town_house/cellular": [0.7, 0.78], "town_house/sun_catcher": [0.72, 0.8],
	"town_house/helix": [0.9, 0.98],
}
const GRANARY_SCALE := {"granary/pod_mast": 0.72}


static func odd_home(vkey: String, ow: Dictionary, biome: int, s: float, r: float) -> String:
	var hut := vkey == "hut/settled"
	if not hut and vkey not in ["town_house/timber", "town_house/cottage", "commons/lodge"]:
		return vkey
	var odd := Otherworld.pick(Otherworld.HUTS if hut else Otherworld.HOUSES, "huts" if hut else "houses", ow, ODD_HOME_SHARE, s, r, biome)
	return odd if odd != "" else vkey


const ODD_HERD_SHARE := 0.7


# A pen of the planet's own beasts in place of an Earth herd (a worn, empty pen stays as it is).
static func odd_pen(pkey: String, ow: Dictionary, biome: int, s: float, r: float) -> String:
	if pkey == "livestock_pen/worn":
		return pkey
	var odd := Otherworld.pick(Otherworld.HERDS, "herds", ow, ODD_HERD_SHARE, s, r, biome)
	return odd if odd != "" else pkey


static func odd_granary(gkey: String, ow: Dictionary, biome: int, s: float, r: float) -> String:
	var odd := Otherworld.pick(Otherworld.GRANARIES, "granaries", ow, ODD_STORE_SHARE, s, r, biome)
	return odd if odd != "" else gkey


# Rowing boats stay rowing boats; the others may be the planet's own craft.
static func odd_boat(bkey: String, ow: Dictionary, biome: int, s: float, r: float) -> String:
	if bkey == "boats/rowing":
		return bkey
	var odd := Otherworld.pick(Otherworld.BOATS, "boats", ow, ODD_BOAT_SHARE, s, r, biome)
	return odd if odd != "" else bkey


# The craft at a harbour, by its village's craft and its coast: kayaks, dugouts, reed boats and
# outriggers where the craft is simple, the plank boats between, and a ship leading a skilled
# port's boats: a dhow on the dry and savanna coasts, a junk on the tropical forest coasts, a cog
# elsewhere. `k` is the boat's place in the harbour's row, `r` its hash, 0..1.
static func harbour_boat(base: String, craft: int, biome: int, k: int, r: float, used := 0) -> String:
	if used & (1 << PLANK_SHIPS) and k == 0 and base == "boats/moored":
		return ship(biome)         # a plank-built ship leads a sea harbour's boats, whatever their craft
	if used & (1 << OUTRIGGER) and k % 2 == 0:
		return "boats/outrigger"   # every other boat where they sail them, whatever the land
	if craft == 2:
		return ship(biome) if k == 0 and base == "boats/moored" else base
	var local := 0.8 if craft == 0 else 0.45
	if biome in [3, 4] and r < local:
		return "boats/kayak"
	if biome in TROPICAL_BIOMES and r < local:
		return "boats/outrigger"
	if biome in ARID_BIOMES and r < local:
		return "boats/reed"
	return "boats/dugout" if craft == 0 else base


# The ship of a coast: a dhow on the dry and savanna coasts, a junk on the tropical forest coasts, a cog
# elsewhere.
static func ship(biome: int) -> String:
	if biome in ARID_BIOMES or biome == 12:
		return "boats/dhow"
	return "boats/junk" if biome in [13, 14] else "boats/cog"


# The cart on a harbour's quay: a travois (a sledge in the cold) where the craft is simple, an ox
# cart where it is skilled, the handcart between.
static func harbour_cart(craft: int, biome: int) -> String:
	if craft == 0:
		return "vehicles/sledge" if biome in COLD_BIOMES else "vehicles/travois"
	return "vehicles/ox_cart" if craft == 2 else "vehicles/handcart"


static func _sum_arr(arr: Variant) -> float:
	var total := 0.0
	if arr is PackedFloat64Array or arr is Array:
		for x in arr:
			total += float(x)
	return total


static func _hash(a: int, b: int) -> float:
	var h := (a * 73856093) ^ (b * 19349663) ^ 0x5bd1e995
	h = (h ^ (h >> 13)) * 1274126177
	h = h ^ (h >> 16)
	return float(h & 0xFFFF) / 65535.0


# One item to place: where (a direction), its model, its scale and facing, and what it shows.
class Item:
	var key: String
	var dir: Vector3
	var at := Vector2.ZERO  # where it stands in layout units east and north of its site (the streets are planned in this plane)
	var scale: float
	var face: Vector3     # a direction it faces (its door, its bow), or ZERO for its yaw
	var yaw: float
	var cell: int
	var biome: int
	var seed: float
	var flags: float
	var lift_m := 0.0     # model metres up (boats on the water, posts in it)
	var anchor: Vector3     # the surface point used for clearance and drawing (float32: good to 0.4 m)
	var ground_r := 0.0     # its distance from the planet's centre in doubles (0: draw at `anchor`)
	var trim_height := 0.0  # world-space adjustment after fitting the base
	var tilt := 0.0       # radians about its length (boats drawn up on a shore)
	var near := false     # it belongs to the near layer
	var row := false      # it stands on a plot of its place's plan, which keeps it clear of its neighbours
	var plinth := 0.0     # the depth of the plinth levelling it, planet radii (0: none)


# Plans the layout: each village, the harbours and raided
# villages, and each road is a slot with a signature of what it depends on.
# A slot whose signature changed is laid out again by a job; the jobs run a
# few milliseconds a frame (_work), and until a slot's job has run its old
# models stand.
func _remove_slot(slot: String) -> void:
	_slots.erase(slot)
	if _solids != null:
		_solids.remove(slot)
	if _structure_solids != null:
		_structure_solids.remove(slot)
		_solid_dirty = true
	_chunks_dirty = true


func _layout(state: Dictionary, focus: Vector3, moved: bool) -> void:
	var so: Dictionary = state.society
	var geo := _geo(so)
	_ms = Time.get_ticks_msec()
	if moved:
		_focus = focus
	var diff: Dictionary = main.sim.places_diff(geo, _focus, DETAIL_KM)
	var near_jobs := _near_jobs()
	if not moved and not diff.changed and near_jobs.is_empty() and not _chunks_dirty:
		return
	for gid in diff.removed_groups:
		_remove_slot("g%d" % gid)
		_village_layouts.erase(gid)
		_camp_sites.erase(gid)
		_town_ways.erase(gid)
	for gid in diff.removed_caches:
		_remove_slot("cache%d" % gid)
	for slot in diff.removed_ruins:
		_remove_slot(slot)
	for k in ruin_sites.keys():
		if not diff.live_ruin_keys.has(k):
			ruin_sites.erase(k)
			ruin_serial += 1
	var target: Vector3 = main.rig.target
	var queued := {}
	for ji in _jobs.size():
		if _jobs[ji] != null:
			queued[String(_jobs[ji][0])] = ji
	var queue_job := func(job: Array) -> void:
		var sk := String(job[0])
		if queued.has(sk):
			_jobs[int(queued[sk])] = job
		else:
			queued[sk] = _jobs.size()
			_jobs.append(job)
	for i in diff.dirty_groups.size():
		var gid: int = diff.dirty_groups[i]
		queue_job.call(["g%d" % gid, diff.dirty_group_sigs[i], "village", gid, target.distance_to(diff.dirty_group_centres[i])])
	for i in diff.dirty_caches.size():
		var gid: int = diff.dirty_caches[i]
		queue_job.call(["cache%d" % gid, diff.dirty_cache_sigs[i], "cache", gid, target.distance_to(diff.dirty_cache_centres[i])])
	for r in diff.dirty_ruins:
		queue_job.call([r[0], r[1], "ruin", [so.marks[r[2]], r[3], r[4]], target.distance_to(r[4])])
	for nj in near_jobs:
		queue_job.call(nj)
	if moved or diff.harbours_dirty:
		queue_job.call(["harbours", diff.harbours_sig, "harbours", null, 0.0])
	if moved or diff.roads_dirty:
		queue_job.call(["roads", diff.roads_sig, "roads", null, 0.0])
	if _jobs.is_empty() and not _chunks_dirty:
		return
	if geo != _biomes_geo:
		_biomes_geo = geo
		_biomes = main.sim.get_texture_b()
	_ctx = {"prepare": true, "sites": view.village_sites, "unit": SceneryAssets.KM_PER_M / _planet_km, "biomes": _biomes, "activity": {},
		"sim": main.sim, "known": view._known(), "exag": main.globe.exaggeration_now,
		"sea": float(state.params.ocean_level_m), "focus": _focus, "geo": geo, "look": view.people_look.layout_copy(),
		"otherworld": Otherworld.profile(state)}
	var fast_sim: bool = not main.state.get("paused", false) and main.speed_years_per_second() >= 2.5
	var pub_ms: int = 6500 if fast_sim else PUBLISH_MS
	_publish_at = Time.get_ticks_msec() + (100 if _chunks.is_empty() else pub_ms)
	# The jobs run from the next frame (_process).


func _near_due() -> bool:
	var eye: Vector3 = main.rig.eye()
	var km := (eye.length() - 1.0) * _planet_km
	if km >= NEAR_LAYER_ALT_KM:
		return km > NEAR_LAYER_ALT_KM * NEAR_LAYER_KEEP and not _near_slots.is_empty()
	return not _chunks.is_empty() and eye.normalized().distance_to(_near_focus) * _planet_km > NEAR_LAYER_MOVE_KM


# The near layer's jobs: the places round the ground under the camera whose homes and lanes are not laid
# out yet, or are out of date. Drops those the camera has left behind.
func _near_jobs() -> Array:
	var eye: Vector3 = main.rig.eye()
	var at := eye.normalized()
	_near_focus = at
	var jobs: Array = []
	var here := {}
	if (eye.length() - 1.0) * _planet_km < NEAR_LAYER_ALT_KM * (1.0 if _near_slots.is_empty() else NEAR_LAYER_KEEP):
		var found: Array = main.sim.near_places(at, NEAR_LAYER_KM * NEAR_LAYER_KEEP)
		var ids: PackedInt32Array = found[0]
		for i in ids.size():
			var slot := "n%d_%d" % [ids[i], found[1][i]]
			var km := at.distance_to(found[3][i]) * _planet_km
			if km > NEAR_LAYER_KM and not _near_slots.has(slot):
				continue
			here[slot] = true
			if _near_slots.get(slot) == found[2][i]:
				continue
			_near_slots[slot] = found[2][i]
			jobs.append([slot, found[2][i], "near", ids[i], km / _planet_km, found[1][i]])
	for slot in _near_slots.keys():
		if not here.has(slot):
			_near_slots.erase(slot)
			_remove_slot(slot)
	return jobs


# The main thread owns the job queue and rendering resources. Only the
# worker mutates the staging buffers and collision grid during
# a batch. Consume them after joining and keep drawing the last publication.
func _work() -> void:
	if _task >= 0:
		if not WorkerThreadPool.is_task_completed(_task):
			return
		_join_batch()
		var t0 := Time.get_ticks_usec()
		_jobs = _jobs.slice(_built)
		if not _new_ruins.is_empty():
			ruin_sites.merge(_new_ruins, true)
			_new_ruins.clear()
			ruin_serial += 1
		if not _published.is_empty():
			var was_empty := _chunks.is_empty()
			var old_pub := _published
			var retired: Array = [_chunks, old_pub, harbours, _harbour_layouts, town_layouts]
			_chunks = old_pub.chunks
			_centres = old_pub.centres
			_radii = old_pub.radii
			_tier_masks = old_pub.tier_masks
			main.sim.sync_place_chunk_index(_key_tier_bits, old_pub.chunk_ids, _centres, _radii,
				_tier_masks, old_pub.flags, old_pub.chunk_key_starts, old_pub.chunk_keys)
			if old_pub.has("solid_sig"):
				var ssig: String = old_pub.solid_sig
				if ssig != _last_solid_sig:
					_last_solid_sig = ssig
					clearance_serial += 1
					_farms_sync_needed = true
			elif was_empty:
				_farms_sync_needed = true
			if _farms_sync_needed and (was_empty or main.state.get("paused", false) or _jobs.is_empty()):
				_farms_sync_needed = false
				view.sync_farms()
			harbours = old_pub.harbours
			_harbour_layouts = old_pub.harbour_layouts
			camp_sites = old_pub.camps
			town_layouts = old_pub.town_layouts
			layouts_serial += 1
			if old_pub.has("far_road_buckets"):
				_queue_far_roads(old_pub.far_road_buckets, bool(main.state.get("paused", false)))
			_assign_bands(true, was_empty)
			_published = {}
			_retire_on_worker(retired)
			_published_ms = Time.get_ticks_msec()
			var fast_pub: bool = not main.state.get("paused", false) and main.speed_years_per_second() >= 2.5
			_publish_at = Time.get_ticks_msec() + (6500 if fast_pub else PUBLISH_MS)
		main._prof("places_work", t0)
	if not _jobs.is_empty() or _chunks_dirty:
		_task = WorkerThreadPool.add_task(_build_batch, false, "place models")


# The native diff pins its snapshot until this queue finishes. Resolve the
# IDs and sort on the worker so a crowded region does not block input.
func _prepare_jobs() -> void:
	var ids := PackedInt32Array()
	for j in _jobs:
		if j[2] in ["village", "cache", "near"]:
			ids.append(j[3])
	var groups := {}
	if _interrupted():
		return
	for entry in _ctx.sim.get_groups_for_layout(ids):
		groups[entry.group.id] = entry.group
		_ctx.activity[entry.group.id] = entry.activity
	for j in _jobs:
		if j[2] in ["village", "cache", "near"]:
			j[3] = groups.get(j[3], {})
	# The roads job fetches its own edges. Don't materialize the network
	# for every layout, especially those discarded during a flight.
	if _interrupted():
		return
	var sea_ports := {}
	for landing in _ctx.sim.get_sea_landings():
		sea_ports[landing.group_id] = true
	_ctx["sea_ports"] = sea_ports
	_jobs.sort_custom(func(a, b):
		# Completed building footprints guide the ruins beside them and the road placement.
		var ra := _job_rank(String(a[2]))
		var rb := _job_rank(String(b[2]))
		if ra != rb:
			return ra < rb
		return a[4] < b[4])


# Lays out the next few places of the queue at once; one by one they would hold up what is drawn.
const LAID_OUT_AT_ONCE := 12
var _laid_out := 0
func _lay_out_ahead() -> void:
	var ids := PackedInt32Array()
	_laid_out = _built
	while _laid_out < _jobs.size() and _jobs[_laid_out][2] == "village" and ids.size() < LAID_OUT_AT_ONCE:
		ids.append(int((_jobs[_laid_out][3] as Dictionary).get("id", -1)))
		_laid_out += 1
	_ctx.sim.lay_out_places(ids)


func _build_batch() -> void:
	if _interrupted():
		return
	if _ctx.prepare:
		_ctx.prepare = false
		_prepare_jobs()
	var t0 := Time.get_ticks_usec()
	_built = 0
	_laid_out = 0
	while _built < _jobs.size() and Time.get_ticks_usec() - t0 < BATCH_US:
		if _interrupted():
			return
		var j: Array = _jobs[_built]
		var slot: String = j[0]
		if j[2] == "village" and _built >= _laid_out:
			_lay_out_ahead()
			if _interrupted():
				return
		if _solids == null:
			_solids = AssetClearance.new(SOLID_STEP_KM / _planet_km)
		if _structure_solids == null:
			_structure_solids = AssetClearance.new(ROAD_STEP_KM / _planet_km)
		if j[2] != "roads":
			_solids.remove(slot)
			_structure_solids.remove(slot)
			_solid_dirty = _solid_dirty or j[2] != "near"
		var items: Array = []       # [chunk, Item]
		var stretches: Array = []   # [chunk, key, a, b, width_unit, model_len_m, lift_m, biome, seed, flags]
		var list: Array = []
		var unit: float = _ctx["unit"]
		var biomes: PackedByteArray = _ctx["biomes"]
		match String(j[2]):
			"village":
				var g: Dictionary = j[3]
				var c := _site_of(g)
				var h_here := 100.0
				var h: PackedFloat32Array = _ctx.sim.map_samples(PackedVector3Array([c])).get("height_m", PackedFloat32Array())
				if h.size() > 0:
					h_here = h[0]
				var chunk := _chunk(c, {}, false)
				var gid := int(g["id"])
				var vlayout := _village(items, chunk, g, c, h_here, unit, biomes, _ctx.get("activity", {}).get(gid, {}))
				items = _on_land(items, slot)
				_camp_sites.erase(gid)
				if g.get("home", Home.VILLAGE) in [Home.BAND, Home.CAMP] and not _remember_shelter(gid, items):
					items = _fit_camp(items, slot, chunk, g, c, h_here, unit, biomes)
				_village_layouts.erase(gid)  # a band or camp has no town for the activity layer
				if not vlayout.is_empty():
					var town: TownDresser = vlayout.town
					vlayout.erase("town")
					items.append_array(_afloat(town.afloat, slot))
					_lay_streets(town, town.streets(-1.0, town.far_age()) + town.paths, func(_x: float, _y: float) -> Dictionary: return chunk)
					_finish_village_layout(gid, vlayout, items)
				list = [chunk]
			"near":
				var afloat: Array = []
				list = _near_place(items, afloat, j[3], int(j[5]), slot, biomes)
				items = _on_land(items, slot)
				items.append_array(_afloat(afloat, slot))
			"cache":
				var g: Dictionary = j[3]
				var c := _dry_site(g["cache_direction"])
				var chunk := _chunk(c, {}, false)
				var cell: int = g["cache_cell"]
				var id: int = g["id"]
				var a := _hash(id, 1) * TAU
				items.append([chunk, _item("early/cache", c, RegionView.frame_at(c), cos(a) * CAMP_STORE, sin(a) * CAMP_STORE,
					unit, a, cell, maxi(0, SceneryView._biome(biomes, cell)), id, 0)])
				items = _on_land(items, slot)
				list = [chunk]
			"harbours":
				_ports.clear()
				_port_layouts.clear()
				_harbours(items, stretches, biomes, unit, list)
				if _interrupted():
					return
				var split := _filter_harbour_items(items, slot)
				items = split[0]
				_place(split[1])
			"ruin":
				_ruin(j[3][0], j[3][1], j[3][2], items, biomes, unit, list)
				if _interrupted():
					return
				items = _on_land(items, slot)
			"roads":
				# The roads are laid in pieces across frames.
				if not _roads_part(j, t0, BATCH_US):
					break
				list = j[7]
		if _interrupted():
			return
		_jobs[_built] = null # release the job and its group data on this worker
		_built += 1
		_place(items)
		_place_stretches(stretches)
		_new_chunks[slot] = {"chunks": list}
		_chunks_dirty = true
		if j[2] == "near":
			_publish_at = mini(_publish_at, _published_ms + NEAR_PUBLISH_MS)   # what the camera looks at doesn't wait for the rest
	if _interrupted():
		return
	if not _new_chunks.is_empty():
		_slots.merge(_new_chunks, true)
		_new_chunks.clear()
	if _built == _jobs.size():
		_ctx.activity.clear()
	if not _chunks_dirty or (_built < _jobs.size() and Time.get_ticks_msec() < _publish_at):
		return
	_chunks_dirty = false
	var chunks: Array = []
	for slot in _slots:
		chunks.append_array(_slots[slot].chunks)
	var centres := PackedVector3Array()
	var radii := PackedFloat32Array()
	var tier_masks := PackedInt32Array()
	var chunk_ids := PackedInt32Array()
	var flags := PackedByteArray()
	var chunk_key_starts := PackedInt32Array()
	var chunk_keys := PackedInt32Array()
	var nc := chunks.size()
	centres.resize(nc)
	radii.resize(nc)
	tier_masks.resize(nc)
	chunk_ids.resize(nc)
	flags.resize(nc)
	chunk_key_starts.resize(nc + 1)
	var road_tbit := 1 << TIERS.keys().find("road")
	var kbuf: Array[int] = []
	for ci in nc:
		if ci % 128 == 0 and _interrupted():
			return
		var ch: Dictionary = chunks[ci]
		var bounds: AABB = ch.bounds
		centres[ci] = bounds.get_center()
		radii[ci] = bounds.size.length() * 0.5
		chunk_ids[ci] = int(ch["id"])
		var has_rg := (ch["road_geo"][0] as PackedVector3Array).size() > 0
		flags[ci] = (1 if bool(ch["road"]) else 0) | (2 if has_rg else 0)
		chunk_key_starts[ci] = kbuf.size()
		var tmask := 0
		for k in ch["items"]:
			tmask |= int(_tier_bit.get(k, 0))
			if _key_to_id.has(k):
				kbuf.append(int(_key_to_id[k]))
		if has_rg:
			tmask |= road_tbit
		tier_masks[ci] = tmask
	chunk_key_starts[nc] = kbuf.size()
	chunk_keys.resize(kbuf.size())
	for ki in kbuf.size():
		chunk_keys[ki] = kbuf[ki]
	var harbours_copy := _ports.duplicate()
	var harbour_layouts_copy := _port_layouts.duplicate()
	var merged_town_layouts := _build_town_layouts(_village_layouts, harbour_layouts_copy)
	_published = {"camps": _camp_sites.duplicate(), "chunks": chunks, "centres": centres, "radii": radii, "tier_masks": tier_masks,
		"chunk_ids": chunk_ids, "flags": flags, "chunk_key_starts": chunk_key_starts, "chunk_keys": chunk_keys,
		"harbours": harbours_copy, "harbour_layouts": harbour_layouts_copy, "town_layouts": merged_town_layouts,
		"solid_dirty": _solid_dirty}
	if _solid_dirty and _solids != null:
		if _interrupted():
			return
		# The near layer stands on its places' own ground (SimCore::sync_farm_layout), which nothing else is put on.
		var boxes := _solids.export_boxes("n")
		_ctx.sim.sync_solid_clearance(clearance_serial + 1, 0.5 / _planet_km, boxes[0], boxes[1])
		_published["solid_sig"] = "%d:%d:%d" % [(boxes[0] as PackedVector3Array).size(), hash(boxes[0]), hash(boxes[1])]
		_solid_dirty = false
	if _far_roads_dirty:
		if _interrupted():
			return
		_far_roads_dirty = false
		var boxes := _road_solids.export_boxes()
		_ctx.sim.sync_road_clearance(clearance_serial + 1, 6.0 / _planet_km, boxes[0], boxes[1])
		_published["far_road_buckets"] = _ctx.sim.build_far_road_buckets(_planet_km, FAR_ROAD_BUCKETS)


# A chunk: what it holds, where (its distance picks its band), and a serial that names it.
func _chunk(centre: Vector3, items: Dictionary, road: bool) -> Dictionary:
	_serial += 1
	return {"centre": centre, "items": items, "road": road, "id": _serial, "bounds": AABB(centre, Vector3.ZERO),
		"road_geo": [PackedVector3Array(), PackedVector3Array(), PackedVector2Array(), PackedColorArray()]}


func _finish_village_layout(gid: int, vlayout: Dictionary, kept_items: Array) -> void:
	var keep_dirs := {}
	for e in kept_items:
		keep_dirs[(e[1] as Item).dir] = true
	var clean_ws: Array = []
	for ws in vlayout.get("workshops", []):
		if keep_dirs.has(ws):
			clean_ws.append(ws)
	vlayout["workshops"] = clean_ws
	var clean_homes: Array = []
	for hdir in vlayout.get("homes", []):
		if keep_dirs.has(hdir):
			clean_homes.append(hdir)
	vlayout["homes"] = clean_homes
	_village_layouts[gid] = vlayout


# Harbour items use two buckets: land_items are filtered by _on_land so
# shore buildings, cargo and beached boats never float; water_items (pier,
# quay edge, moored boats) stay in the water / seawall zone.
func _filter_harbour_items(tagged: Array, slot: String) -> Array:
	var land_items: Array = []
	var water_items: Array = []
	for entry in tagged:
		if bool(entry[2]):
			water_items.append([entry[0], entry[1]])
		else:
			land_items.append([entry[0], entry[1]])
	var land := _on_land(land_items, slot)
	# The pier, quay and posts are designed to meet. Check the objects on them
	# against other loose objects, and keep bobbing hulls clear of both groups.
	var dirs := PackedVector3Array()
	for entry in water_items:
		dirs.append((entry[1] as Item).dir)
	if dirs.is_empty():
		return [land, water_items]
	var known: Array = _ctx.known
	var points: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], dirs, _ctx.exag, true)
	var fixed := AssetClearance.new(4.0 / _planet_km)
	var loose := AssetClearance.new(4.0 / _planet_km)
	var kept: Array = []
	for i in mini(points.size(), water_items.size()):
		var entry: Array = water_items[i]
		var it: Item = entry[1]
		var model: AABB = _model_bounds.get(it.key, AABB())
		it.anchor = points[i]
		it.ground_r = 0.0
		var xf := Transform3D(_item_basis(it), it.anchor + it.dir * (it.lift_m * it.scale + it.trim_height))
		var box := xf * model
		var hull := it.key.begins_with("boats/")
		var support := it.key in ["dock/quay", "dock/pier", "harbour_props/dock_post"]
		if hull:
			if fixed.overlaps(box) or loose.overlaps(box) or _solids.overlaps(box):
				continue
			if _dry_points(AssetClearance.footprint(xf, model), 0.35 - DRY_MIN_M).has(1):
				continue
		elif not support and (loose.overlaps(box) or _solids.overlaps(box)):
			continue
		if support:
			fixed.add(slot, box)
		else:
			loose.add(slot, box)
		kept.append(entry)
		# Deck dressing needs a clear space from natural scenery and passing traffic.
		_solids.add(slot, box)
		_structure_solids.add(slot, box)
	return [land, kept]


static func _build_town_layouts(village_layouts: Dictionary, harbour_layouts: Dictionary) -> Dictionary:
	var out := {}
	for gid in village_layouts:
		var merged: Dictionary = village_layouts[gid]
		if harbour_layouts.has(gid):
			merged = merged.duplicate()
			var hl: Dictionary = harbour_layouts[gid]
			for k in hl:
				merged[k] = hl[k]
		out[gid] = merged
	for gid in harbour_layouts:
		if not out.has(gid):
			out[gid] = harbour_layouts[gid]
	return out


# Sets item.face so model -Z points toward `target_dir`.
static func _face_neg_z(it: Item, from_dir: Vector3, target_dir: Vector3) -> void:
	var fn := from_dir.normalized()
	it.face = (fn + (fn - target_dir.normalized())).normalized()


# Adds stockpile props beside a storehouse strictly from TownFlow stocks and storm state.
func _append_stockpile_yard(items: Array, chunk: Dictionary, id: int, c: Vector3, f: Array,
		store_xy: Vector2, store_ang: float, unit: float, cell: int, biome: int, act: Dictionary) -> void:
	var stock: PackedFloat64Array = act.get("stock", PackedFloat64Array())
	var imp: PackedFloat64Array = act.get("imported_stock", PackedFloat64Array())
	var blocked_bits := int(act.get("storm_blocked_goods", 0))
	var draw_bits := int(act.get("storm_draw_goods", 0))
	var slots: Array = []
	var add_slot := func(prop_key: String):
		if slots.size() < 6 and prop_key != "":
			slots.append(prop_key)
	var gv := func(arr: PackedFloat64Array, k: int) -> float:
		return float(arr[k]) if k < arr.size() else 0.0
	# Sea-traded goods first (salt 3, fiber 5, timber 4): show imported stacks or empty skids when storm-drawn.
	for gk in [3, 5, 4]:
		var st: float = gv.call(stock, gk)
		var iv: float = gv.call(imp, gk)
		var imp_key := String(GOOD_IMPORT_KEYS.get(gk, ""))
		var drawn: bool = ((blocked_bits | draw_bits) & (1 << gk)) != 0
		if iv > 3.0 and (st >= 12.0 or not drawn):
			add_slot.call(imp_key)
			if st > 120.0 and iv > 40.0:
				add_slot.call(imp_key)
		elif drawn:
			if st >= 10.0 and iv > 2.0:
				add_slot.call(imp_key)
			add_slot.call("cargo/empty_skids")
		elif gk == 4 and st - iv > 8.0:
			add_slot.call("cargo/timber_local")
	# Local grain, timber and fish reserves.
	var grain: float = gv.call(stock, 0)
	if grain > 16.0:
		add_slot.call("cargo/grain_local")
		if grain > 180.0:
			add_slot.call("cargo/grain_local")
	var loc_tim: float = float(gv.call(stock, 4)) - float(gv.call(imp, 4))
	if loc_tim > 12.0:
		add_slot.call("cargo/timber_local")
	var fish: float = gv.call(stock, 2)
	if fish > 5.0:
		add_slot.call("cargo/fish_local")
	if slots.is_empty():
		return
	var rad := Vector2(cos(store_ang), sin(store_ang))
	var tang := Vector2(-rad.y, rad.x)
	var yard_center := store_xy + tang * 0.95 - rad * 0.28
	for i in slots.size():
		var col := i % 3 - 1
		var row := i / 3
		var xy := yard_center + tang * (row * 0.56) + rad * ((col - 0.5) * 0.54)
		var it := _item(slots[i], c, f, xy.x, xy.y, unit * 1.12, store_ang + PI * 0.5, cell, biome, id * 53 + i, 0.0)
		items.append([chunk, it])


# A village's models: square, storehouse, active stockpiles, workshops, homes and pens.
func _village(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, h_here: float, unit: float,
		biomes: PackedByteArray, act: Dictionary) -> Dictionary:
	var f := RegionView.frame_at(c)
	var id := int(g["id"])
	var cell := int(g["cell"])
	var biome := SceneryView._biome(biomes, cell)
	if biome < 0:
		biome = 8
	var level := clampi(int(g.get("level", 2)), 0, 5)
	var lv3 := mini(level, 3)   # the tables below stop at a town; cities and great cities add homes and quarters
	var population_tier := _pop_tier(g)
	var home_tier := maxi(level, population_tier)
	var ht3 := mini(home_tier, 3)
	var pop := float(g.get("population", 50.0))
	var way := int(g.get("way", 0))
	var empty := float(g.get("stores_years", 1.0)) < 0.08
	var rot := _hash(id, 1) * TAU
	var shore: Vector3 = g.get("coast_direction", Vector3.ZERO)
	if g.get("on_river", false):
		var bank: Array = _ctx.sim.river_nearest(c)
		if float(bank[0]) <= 0.45:
			shore = bank[2]
	if shore != Vector3.ZERO:
		var waterward := shore - c
		rot = atan2(waterward.dot(f[1]), waterward.dot(f[2])) + PI * 0.5
	var home: int = g.get("home", Home.VILLAGE)
	var pid := int(g.get("people", -1))   # whose look the buildings take (people_look.gd)
	var craft := craft_tier(g)
	var people_wall: int = _ctx.look.wall_kind(pid)       # the people's building material
	# The village builds in stone for want of timber, or because its masons dress it (masonry).
	var short_of_timber := int(g.get("stone", 0)) != 0 or (int(g.get("practices", 0)) & (1 << MASONRY)) != 0
	# Before the first village: a band's or camp's fire is what makes a place lived in.
	var flags := FOOD | (INHABITED if g.get("hearth", false) else 0)
	# Built From Every Age: the age its works show, and the traditions its land calls for.
	var era := era_of(g)
	var styles := StructureCatalogue.styles_for(biome, h_here)
	if home == Home.BAND or home == Home.CAMP:
		_early(items, chunk, g, c, f, unit, biome, rot)
		# Bands and camps keep their camp art (no square, boardwalk, lanterns or yard) and set up their work ground.
		_signatures(items, chunk, g, c, f, unit, biome, rot, CAMP_SIGNATURE_R, era, styles, flags)
		return {}
	var layout := {"id": id, "cell": cell, "biome": biome, "site": c, "square_pos": c, "pop": pop,
		"storehouse_pos": c, "workshops": [], "homes": [], "act": act}
	var plan: Dictionary = _ctx.sim.town_plan(id, -1)
	if plan.is_empty():
		return {}
	var first := items.size()
	var town := TownDresser.new(self, g, plan, -1, biome, h_here)
	town.chunk_of = func(_x: float, _y: float) -> Dictionary: return chunk
	town.out = items
	town.assign_yards(act)
	layout["town"] = town

	# Town square / civic heart: hall for large centres, cobble boardwalk, well, market, ambient lanterns.
	# Knowledge travels: a chief's seat has the great hall where the village hall would stand (the
	# same 13 x 8 m footprint), and the square, market and storehouse are spaced as for a hall.
	var seat: bool = g.get("seat", false)
	var has_hall := seat or ((level >= 2 or pop >= 400.0) and level >= 3)
	if seat:
		items.append([chunk, _styled(_item("civic/mud_palace" if level >= 4 and int(g.get("practices", 0)) & (1 << MASONRY) else "seats/chief_hall", c, f, 0.0, 0.0, unit * 1.0, rot, cell, biome, id, INHABITED), pid)])
	elif has_hall:
		items.append([chunk, _fed(_item("commons/hall" if _ctx.look.roof_form(pid) == PeopleLook.Roof.GABLE else _form("hall/settled", pid), c, f, 0.0, 0.0, unit * 1.0, rot, cell, biome, id, flags), id)])
	if (seat or has_hall) and SceneryAssets.has("town_props/banner/LOD0"):
		# The people's banner beside its hall or chief's seat (trim and accent colours).
		var bn_xy := Vector2(cos(rot + 1.5), sin(rot + 1.5)) * 0.95
		items.append([chunk, _styled(_item("town_props/banner", c, f, bn_xy.x, bn_xy.y, unit * 1.1, rot, cell, biome, id + 6, 0.0), pid)])
	if home_tier >= 1:
		var well_xy := Vector2(cos(rot + 2.05), sin(rot + 2.05)) * 0.85
		items.append([chunk, _item("town_props/well", c, f, well_xy.x, well_xy.y, unit * 1.15, rot, cell, biome, id + 3, 0.0)])
		layout["square_pos"] = _offset(c, f, well_xy.x * 0.5, well_xy.y * 0.5)
		var mkt_xy := Vector2(cos(rot - 0.85), sin(rot - 0.85)) * (1.68 if has_hall else 1.12)
		var mkt := _fed(_item("commerce/market_stalls" if int(g.get("roles", 0)) & 1 else "commons/market", c, f, mkt_xy.x, mkt_xy.y, unit * 1.13, 0.0, cell, biome, id + 4, flags), id)
		mkt.face = c
		items.append([chunk, mkt])
		var bw_xy := mkt_xy * 0.48
		var bw := _item("town_props/boardwalk", c, f, bw_xy.x, bw_xy.y, unit * 0.9, 0.0, cell, biome, id + 2, 0.0)
		bw.face = mkt.dir
		items.append([chunk, bw])
		var lan_xy := Vector2(cos(rot + 0.1), sin(rot + 0.1)) * 0.92
		var lan := _item("town_props/lantern", c, f, lan_xy.x, lan_xy.y, unit * 1.18, 0.0, cell, biome, id + 5, float(LANTERN))
		_face_neg_z(lan, lan.dir, c)
		items.append([chunk, lan])

	# Central storehouse + truthful stockpile yard (set laterally to keep square & yard visible).
	var store_ang := rot + 1.15
	var store_r := 1.65 if has_hall else 1.25
	var store_xy := Vector2(cos(store_ang), sin(store_ang)) * store_r
	if home_tier >= 1:
		var sh := _fed(_item(_form("town_house/storehouse", pid), c, f, store_xy.x, store_xy.y, unit * 0.88, 0.0, cell, biome, id + 9, flags), id)
		sh.face = c
		items.append([chunk, sh])
		layout["storehouse_pos"] = sh.dir
	_append_stockpile_yard(items, chunk, id, c, f, store_xy, store_ang, unit, cell, biome, act)

	# The oldest homes, the yards at work and what stands round the square (TownDresser). The near layer
	# adds the rest.
	for k in town.far_homes():
		var it := town.home(k)
		if k < 14:   # the town's walkers and carts keep to its oldest homes
			(layout["homes"] as Array).append(it.dir)
	var yards_from := items.size()
	town.lay_yards()
	var granary := Vector2.INF
	for e in items.slice(yards_from):
		var it: Item = e[1]
		if it.key.begins_with("workshop/"):
			(layout["workshops"] as Array).append(it.dir)
		elif it.key.begins_with("granary/") and granary == Vector2.INF:
			granary = it.at
	town.lay_square_edge(rot, has_hall)
	town.lay_waterfront((_ctx.sea_ports as Dictionary).has(id))
	layout["mills"] = town.lay_mills()
	layout["civic"] = town.lay_civic()
	layout["works"] = town.lay_works()
	_early(items, chunk, g, c, f, unit, biome, rot, granary)
	layout["standing"] = _standing(items, first)
	layout["street"] = town.for_street()
	_note_ways(id, town)
	return layout


# What stands round the square, for the people who walk there: [its spot in metres, how far it reaches].
func _standing(items: Array, first: int) -> Array:
	var out := []
	for i in range(first, items.size()):
		var it: Item = items[i][1]
		var at := it.at / PLAN_PER_M
		if at.length() > 40.0 or it.key.begins_with("town_props/boardwalk") or it.key.begins_with("people/"):
			continue
		var size: Vector3 = (_model_bounds.get(it.key, AABB()) as AABB).size * it.scale * _planet_km * 1000.0   # metres
		out.append([at, 0.55 * sqrt(maxf(size.x * size.z, 0.0))])
	return out


# Where a place's streets run and its landing lies, for the roads and the harbour that meet them.
func _note_ways(id: int, town: TownDresser) -> void:
	var corners := PackedVector3Array()
	for way in town.streets(-1.0, town.age):
		if int(way[1]) < 2:
			for p: Vector2 in way[0]:
				corners.append(_offset(town.c, town.f, p.x * PLAN_PER_M, p.y * PLAN_PER_M))
	var landing := Vector3.ZERO
	if town.plan.has("landing"):
		var l: Vector3 = town.plan.landing
		landing = _offset(town.c, town.f, l.x * PLAN_PER_M, l.y * PLAN_PER_M)
	var w: Vector2 = town.plan.to_water
	_town_ways[id] = [town.c, corners, landing, _offset(town.c, town.f, w.x * 2000.0 * PLAN_PER_M, w.y * 2000.0 * PLAN_PER_M) - town.c]


# One place's near layer: [its chunks], a few hundred metres across each, with `items` to be fitted to the land.
func _near_place(items: Array, afloat: Array, g: Dictionary, k: int, slot: String, biomes: PackedByteArray) -> Array:
	if g.is_empty():
		return []
	var plan: Dictionary = _ctx.sim.town_plan(int(g["id"]), k)
	if plan.is_empty():
		return []
	var c: Vector3 = plan.site
	var biome := SceneryView._biome(biomes, int(g["cell"]))
	var h: PackedFloat32Array = _ctx.sim.map_samples(PackedVector3Array([c])).get("height_m", PackedFloat32Array())
	var town := TownDresser.new(self, g, plan, k, 8 if biome < 0 else biome, h[0] if h.size() > 0 else 100.0)
	var chunks := {}
	town.chunk_of = func(x: float, y: float) -> Dictionary:
		var at := Vector2i(floori(x / NEAR_CHUNK_M), floori(y / NEAR_CHUNK_M))
		if not chunks.has(at):
			chunks[at] = _chunk(_offset(town.c, town.f, (at.x + 0.5) * NEAR_CHUNK_M * PLAN_PER_M, (at.y + 0.5) * NEAR_CHUNK_M * PLAN_PER_M), {}, false)
		return chunks[at]
	town.out = items
	town.afloat = afloat
	town.assign_yards(_ctx.get("activity", {}).get(int(g["id"]), {}))
	var drawn := 0
	var streets_from := -1.0
	if k < 0:
		drawn = town.far_homes()
		streets_from = town.far_age()
	else:
		town.near = true
		town.lay_yards()
		town.lay_waterfront(false)
		town.lay_mills()
		town.lay_civic()
		town.lay_works()
		_lay_lane(town)
	town.lay_near(drawn)
	town.lay_wall()
	_lay_runs(town)
	_lay_streets(town, town.streets(streets_from, maxf(town.age, float(plan.age_before))) + town.paths, town.chunk_of)
	_wear(town)
	return chunks.values()


# The least of its streets that are paved (0: the first ones, 1: those off them too), or -1.
func _paved_rank(town: TownDresser) -> int:
	return 1 if town.level >= 4 else (0 if town.level >= 3 or (town.home_tier >= 2 and town.used & (1 << ROADS)) else -1)


# The streets of a place (TownDresser.streets): beaten footpaths in a village, dressed stone on the first
# streets of a town or where a people builds roads.
func _lay_streets(town: TownDresser, ways: Array, chunk_of: Callable) -> void:
	var paved := _paved_rank(town)
	for way in ways:
		var pts: PackedVector2Array = way[0]
		var rank: int = way[1]
		var pave := rank <= paved
		var half_m: float = [2.3, 1.7, 1.2][rank] if town.home_tier >= 3 else [1.6, 1.3, 1.0][rank]
		var dirs := PackedVector3Array()
		for p in pts:
			dirs.append(_offset(town.c, town.f, p.x * PLAN_PER_M, p.y * PLAN_PER_M))
		var dry := _dry_points(dirs, -DRY_MIN_M)
		var run := PackedVector3Array()
		var from := 0
		for k in dirs.size() + 1:
			# A chunk's worth at a time, each piece beginning where the last one ended.
			if k == dirs.size() or not dry[k] or run.size() >= 20:
				if run.size() >= 2:
					_append_road_ribbon(chunk_of.call(pts[from].x, pts[from].y), run, half_m, pave, 0.92 if pave else 0.80,
						from == 0, k == dirs.size())
				run = PackedVector3Array([run[run.size() - 1]]) if k < dirs.size() and dry[k] and run.size() >= 2 else PackedVector3Array()
				from = maxi(k - 1, 0)
			if k < dirs.size() and dry[k]:
				run.append(dirs[k])


# The footpath from an outlying place to the streets of the main one, broken where a river cuts it (a ford).
const LANE_STEP_KM := 0.07
func _lay_lane(town: TownDresser) -> void:
	if not _town_ways.has(town.id) or town.lived < 2:
		return
	var from := town.c
	var to := _nearest_corner(town.id, from, _town_ways[town.id][0])
	var km := from.angle_to(to) * _planet_km
	if km < 0.1 or km > 16.0:
		return
	var steps := clampi(ceili(km / LANE_STEP_KM), 2, 220)
	var side := from.cross(to).normalized()
	var sway := minf(0.035 * km, 0.16) / _planet_km
	var phase := TAU * town._h(0, 811)
	var dirs := PackedVector3Array()
	for i in steps + 1:
		var t := float(i) / steps
		var bend := sin(PI * t) * (0.65 * sin(2.4 * km * t + phase) + 0.35 * sin(6.1 * km * t + 2.0 * phase))
		dirs.append((from.slerp(to, t) + side * sway * bend).normalized())
	var dry := _dry_points(dirs, -DRY_MIN_M)
	var run := PackedVector3Array()
	for i in dirs.size() + 1:
		var open: bool = i < dirs.size() and dry[i] and float(_ctx.sim.river_clearance(dirs[i])) > 0.004
		if not open or run.size() >= 20:
			if run.size() >= 2:
				var d := run[0] - town.c
				_append_road_ribbon(town.chunk_of.call(d.dot(town.f[2]) * _planet_km * 1000.0, d.dot(town.f[1]) * _planet_km * 1000.0),
					run, 1.0, false, 0.72, false, false)
			run = PackedVector3Array([run[run.size() - 1]]) if open and not run.is_empty() else PackedVector3Array()
		if open:
			run.append(dirs[i])


# Fences, hedges and walls (TownDresser.runs), piece by piece along the ground. Worked out in metres about
# the site, in doubles: float32 directions on a planet are good to 0.4 m, which would leave gaps between them.
const RUN_MAX_GRADE := 0.36
func _lay_runs(town: TownDresser) -> void:
	if town.runs.is_empty():
		return
	var dirs := PackedVector3Array()
	for r in town.runs:
		for p: Vector2 in [r[1], r[2]]:
			dirs.append(_offset(town.c, town.f, p.x * PLAN_PER_M, p.y * PLAN_PER_M))
	var known: Array = _ctx.known
	var radii: PackedFloat64Array = _ctx.sim.land_samples(known[0], known[1], dirs, _ctx.exag)[2]
	if radii.size() != dirs.size():
		return
	var m := 1.0 / (_planet_km * 1000.0)
	var c := town.c
	var e: Vector3 = town.f[2]
	var n: Vector3 = town.f[1]
	var at := func(p: Vector2, r: float, centre: Vector3) -> Vector3:
		var x := float(c.x) + (float(e.x) * p.x + float(n.x) * p.y) * m
		var y := float(c.y) + (float(e.y) * p.x + float(n.y) * p.y) * m
		var z := float(c.z) + (float(e.z) * p.x + float(n.z) * p.y) * m
		var s := r / sqrt(x * x + y * y + z * z)
		return Vector3(x * s - float(centre.x), y * s - float(centre.y), z * s - float(centre.z))
	for i in town.runs.size():
		var r: Array = town.runs[i]
		var a2: Vector2 = r[1]
		var b2: Vector2 = r[2]
		var long := a2.distance_to(b2)
		if absf(radii[2 * i + 1] - radii[2 * i]) > RUN_MAX_GRADE * long * m \
				or float(_ctx.sim.river_clearance(dirs[2 * i])) < 0.004 or not SceneryAssets.has(String(r[0]) + "/LOD0"):
			continue
		var chunk: Dictionary = town.chunk_of.call(0.5 * (a2.x + b2.x), 0.5 * (a2.y + b2.y))
		var centre: Vector3 = chunk["centre"]
		var from: Vector3 = at.call(a2, radii[2 * i], centre)
		var to: Vector3 = at.call(b2, radii[2 * i + 1], centre)
		var along := (to - from).normalized()
		var out := along.cross(dirs[2 * i]).normalized()
		var up := out.cross(along)
		var s: float = town.unit
		var x := along * (long / float(r[3])) * s
		var o := (from + to) * 0.5
		var key := NEAR_MARK + String(r[0])
		var store: Dictionary = chunk["items"]
		var arr: PackedFloat32Array = store.get(key, PackedFloat32Array())
		arr.append_array([x.x, up.x * s, out.x * s, o.x, x.y, up.y * s, out.y * s, o.y, x.z, up.z * s, out.z * s, o.z,
			float(town.cell), float(town.biome), _hash(town.seed0, i + 90000), 0.0])
		store[key] = arr
		chunk["bounds"] = (chunk["bounds"] as AABB).merge(AABB(o + centre, Vector3.ZERO).grow(4.0 * s))


# What stands in the water or over its edge (TownDresser.afloat): on the surface, whatever lies under it.
# A boat keeps clear of what is there already; the landing goes first.
func _afloat(entries: Array, slot: String) -> Array:
	var kept: Array = []
	if entries.is_empty():
		return kept
	var dirs := PackedVector3Array()
	for entry in entries:
		dirs.append((entry[1] as Item).dir)
	var known: Array = _ctx.known
	var points: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], dirs, _ctx.exag, true)
	for i in mini(points.size(), entries.size()):
		var it: Item = entries[i][1]
		if not _model_bounds.has(it.key):
			continue
		it.anchor = points[i]
		it.ground_r = 0.0
		var box := Transform3D(_item_basis(it), it.anchor + it.dir * it.lift_m * it.scale) * (_model_bounds[it.key] as AABB)
		var claim := AABB(box.get_center() - box.size * 0.35, box.size * 0.7)
		if it.key.begins_with("boats/") and _solids.overlaps(claim):
			continue
		_solids.add(slot, claim)
		_structure_solids.add(slot, claim)
		kept.append(entries[i])
	return kept


# The water's edge nearest a landing, `at` metres from the site: [the edge in metres, the bearing out over
# the water], or empty where there is none within reach.
const LANDING_REACH_M := 90.0
func _water_edge(town: TownDresser, at: Vector2) -> Array:
	var m := _planet_km * 1000.0
	var dir := _offset(town.c, town.f, at.x * PLAN_PER_M, at.y * PLAN_PER_M)
	if town.front == 1:
		var hit: Array = _ctx.sim.river_nearest(dir)
		if float(hit[0]) * 1000.0 > LANDING_REACH_M:
			return []
		var away: Vector3 = hit[1]
		var bank := (hit[2] as Vector3) + away * (float(hit[3]) / _planet_km) - town.c
		var out := -Vector2(away.dot(town.f[2]), away.dot(town.f[1])).normalized()
		return [Vector2(bank.dot(town.f[2]), bank.dot(town.f[1])) * m, out, 2000.0 * float(hit[3])] if out != Vector2.ZERO else []
	var toward: Vector2 = town.plan.to_water
	var dirs := PackedVector3Array()
	for k in int(LANDING_REACH_M / 1.5):
		var p := at + toward * 1.5 * k
		dirs.append(_offset(town.c, town.f, p.x * PLAN_PER_M, p.y * PLAN_PER_M))
	var dry := _dry_points(dirs, -DRY_MIN_M)
	var wet := dry.find(0)
	return [at + toward * 1.5 * wet, toward, 200.0] if wet > 0 else []


# The ground people have worn bare: the square, the space before each door, the yards.
const WORN := 0.5                   # the road ribbon's kind for it (road.gdshader)
const SQUARE := 0.85               # and for the square, SQUARE_M to its ragged edge
const SQUARE_M := 23.0
func _wear(town: TownDresser) -> void:
	var patch := func(at: Vector2, way: float, half: float, long: float, strength: float) -> void:
		var d := Vector2(cos(way), sin(way)) * long * 0.5
		var pts := PackedVector3Array()
		for t: float in ([-1.0, 0.0, 1.0] if long > 16.0 else [-1.0, 1.0]):
			var p: Vector2 = (at + d * t) * PLAN_PER_M
			pts.append(_offset(town.c, town.f, p.x, p.y))
		_append_road_ribbon(town.chunk_of.call(at.x, at.y), pts, half, false, strength, false, false, WORN)
	var busy := 0.62 if town.home_tier >= 2 else 0.5
	if town.outlying < 0:
		_lay_square(town)
	else:
		for q in 4:
			patch.call(Vector2.from_angle(TAU * q / 4.0 + 0.6) * 8.0, 0.8 * q, 13.0, 27.0, busy)
	for i in town.lived:
		var o := i * TownDresser.STRIDE
		if int(town.homes[o + 4]) & 7 == TownDresser.Kind.BACKLAND:
			patch.call(town._at(town.homes, i, 0.0, -1.0), town.homes[o + 2], 5.0, 11.0, busy * 0.8)
		else:
			patch.call(town._at(town.homes, i, 0.0, -3.0), town.homes[o + 2], 5.6, 13.5, busy)
	for j in town.yard_uses.size():
		patch.call(town._at(town.yards, j, 0.0, -1.0), town.yards[j * TownDresser.STRIDE + 2], 11.0, 23.0, busy)


# The open ground its first streets meet at, beaten by feet and wheels, and paved once they are. Fitted to
# the land on a grid, so it lies on a slope as the streets do.
func _lay_square(town: TownDresser) -> void:
	const N := 12
	var step := 2.0 * (SQUARE_M + 5.0) / N
	var dirs := PackedVector3Array()
	var spots := PackedVector2Array()
	for j in N + 1:
		for i in N + 1:
			var p := Vector2(i - N * 0.5, j - N * 0.5) * step
			spots.append(p)
			dirs.append(_offset(town.c, town.f, p.x * PLAN_PER_M, p.y * PLAN_PER_M).normalized())
	var radii: PackedFloat64Array = _ctx.sim.land_samples(_ctx.known[0], _ctx.known[1], dirs, _ctx.exag)[2]
	if radii.size() != dirs.size():
		return
	var chunk: Dictionary = town.chunk_of.call(0.0, 0.0)
	var centre: Vector3 = chunk["centre"]
	var geo: Array = chunk["road_geo"]
	var lift := 0.10 * SceneryAssets.KM_PER_M / _planet_km
	var dress := Color(SQUARE, 1.0 if _paved_rank(town) >= 0 else 0.0, SQUARE_M / 32.0, 0.92)
	var at := PackedVector3Array()
	for k in dirs.size():
		var r := radii[k] + lift
		at.append(Vector3(float(dirs[k].x) * r - float(centre.x), float(dirs[k].y) * r - float(centre.y), float(dirs[k].z) * r - float(centre.z)))
		chunk["bounds"] = (chunk["bounds"] as AABB).expand(at[k] + centre)
	for j in N:
		for i in N:
			var a := j * (N + 1) + i
			for k: int in [a, a + N + 2, a + 1, a, a + N + 1, a + N + 2]:
				geo[0].append(at[k])
				geo[1].append(dirs[k])
				geo[2].append(spots[k])
				geo[3].append(dress)


# Knowledge travels: a village shows what its people do, believe and how they
# decide, so the player reads it from the ground (sim/culture.h). Nothing is
# drawn for what a village only knows of: only what it uses.
const GRANARIES := 0
const PLOUGH := 2
const PALISADES := 3
const DRYING := 4
# Capabilities You Can See (culture.h's Practice): the bits of the snapshot's "practices".
const POTTERY := 5
const WEAVING := 6
const COPPER := 7
const BRONZE := 8
const IRON := 9
const WHEEL := 10
const ROADS := 11
const MASONRY := 12
const WEIRS := 14
const TENDED_WILD := 15
const OUTRIGGER := 16
const SMOKE_HOUSES := 18
const GARDENS := 19
const MILK_FELT := 20
const PLANK_SHIPS := 21
const STAR_PATHS := 17
const TALLIES := 22
const CALENDAR := 23
const KNOTS := 24
const WRITING := 25
const WEIGHTS := 26
const SHELL_MONEY := 27
const COIN := 28
const LENDING := 29
const MEMORY_KEEPERS := 30
const SCHOOLS := 31
const WRITTEN_LAW := 32
const WATER_LIFT := 38
const WATERMILL := 39
const WINDMILL := 40
const PUMPS := 42
const BEDDED := ["drain", "barrier", "sick_mark", "calendar_stones", "star_stones", "keepers_circle", "track"]
# What of a village's water, power and health shows (the snapshot's "civics": civic::seen, sim/civic.h).
const SEEN_WATER_TURNS := 1
const SEEN_WIND_TURNS := 2
const SEEN_WELLS := 2                # three bits from here: how many dug wells
const SEEN_DRAINS := 1 << 5
const SEEN_SPRINGS := 1 << 6
const SEEN_FURNACE := 1 << 7
const SEEN_FURNACE_LIT := 1 << 8
const SEEN_SICK := 9                 # two bits from here: 0 none to 3
const SEEN_SHUT := 1 << 11
const SEEN_TENDING := 1 << 12
const SEEN_LIFT_TURNS := 1 << 13
const SEEN_PUMP_TURNS := 1 << 14
const SEEN_SHOPS := 15               # two bits from here: 0 none, 1 standing idle, 2 at work (industry::seen)
const SEEN_FORGE := 1 << 17
const SEEN_BLAST := 1 << 18
const SEEN_BLAST_LIT := 1 << 19
const SEEN_ENGINE := 1 << 20
const SEEN_ENGINE_RUNS := 1 << 21
const SEEN_HALT := 1 << 22
const RUN_M := 8.0                   # one palisade or wall model's length


# Built From Every Age: the structures a place sets up beyond its homes (signature_purposes), each the
# work of its age in a tradition its land calls for (StructureCatalogue.pick), round the place at `r0`
# (layout units) plus half the structure's own width, facing it. A people's places choose alike (the
# draw is the people's hash), so peoples on the same land differ and a people's own villages agree.
# Landmarks wait for a village of some size; a purpose with nothing of its age falls back at most one
# age. Each turns aside from a town's quarters and the structures before it (_clear_spot), then yields
# to the homes and civic buildings in the clearance pass (_on_land).
const CAMP_SIGNATURE_R := 1.6       # past a band's or camp's shelters and its cache
const SIGNATURE_TURNS := 36         # bearings tried round the place for a structure's spot
const SIGNATURE_STEPS := 4          # rings tried outward when every bearing is taken
const SIGNATURE_STEP := 2.0         # layout units between those rings
const SIGNATURE_BACKSTEP := 1       # ages a village's purpose may fall back (a town's none: signature_min_era)


# The oldest age a place's structures may come from: a village's may be one age behind it where its own
# age has nothing for a purpose; a town (level 3 and up) shows only its own age's, or leaves the purpose
# empty, so a large place never reads as an older one.
static func signature_min_era(era: int, level: int) -> int:
	return era if level >= 3 else maxi(0, era - SIGNATURE_BACKSTEP)


func _signatures(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, f: Array, unit: float, biome: int, rot: float,
		r0: float, era: int, styles: Array, flags: float, taken: Array = []) -> void:
	# `taken`: discs (x, y, radius in layout units) the structures keep off, such as a town's quarters.
	var id := int(g["id"])
	var pid := int(g.get("people", -1))
	var cell := int(g["cell"])
	var landmark_ok := int(g.get("level", 2)) >= 2 and int(g.get("home", Home.VILLAGE)) != Home.CAMP
	var wants := signature_purposes(g, era)
	var n := wants.size()
	var placed := {}
	var seen := {}
	var clear_of := taken.duplicate()
	for k in n:
		var purpose := String(wants[k][0])
		var who := pid if pid >= 0 else id
		# The draw is the people's for the purpose (a second of a purpose draws again), whatever else the place sets up.
		var salt := 640 + (purpose.hash() & 0xff) + 300 * int(seen.get(purpose, 0))
		seen[purpose] = int(seen.get(purpose, 0)) + 1
		var key := StructureCatalogue.pick(purpose, era, styles, wants[k][1], _hash(who, salt), landmark_ok,
			purpose not in ["work", "farm"], 0.0, signature_min_era(era, int(g.get("level", 2))))
		if key == "" or placed.has(key) or not SceneryAssets.has(key + "/LOD0"):
			continue
		placed[key] = true
		var a := rot + 0.4 + TAU * (float(k) + 0.3 * _hash(id, 660 + k)) / float(n)
		var half := 0.5 * StructureCatalogue.extent_m(key) * PLAN_PER_M
		var corner := half * sqrt(2.0)
		var at := _clear_spot(a, r0 + half, corner, clear_of)
		clear_of.append(Vector3(at.x, at.y, corner))
		var it := _fed(_item(key, c, f, at.x, at.y, unit, 0.0, cell, biome, id * 53 + k, flags), id)
		it.face = c
		items.append([chunk, it])


# Where a structure reaching `size` from its middle (layout units) stands nearest bearing `a` at `r`, clear of
# the discs in `taken` (x, y, radius): the bearings nearest `a` first, then the next ring out. Where none
# is clear it stands at `a`, and the clearance pass decides.
static func _clear_spot(a: float, r: float, size: float, taken: Array) -> Vector2:
	for step in SIGNATURE_STEPS:
		var rr := r + SIGNATURE_STEP * float(step)
		for j in SIGNATURE_TURNS:
			var turn := TAU / float(SIGNATURE_TURNS) * float((j + 1) / 2) * (1.0 if j % 2 == 1 else -1.0)
			var p := Vector2(cos(a + turn), sin(a + turn)) * rr
			var clear := true
			for d in taken:
				var disc: Vector3 = d
				if p.distance_to(Vector2(disc.x, disc.y)) < disc.z + size:
					clear = false
					break
			if clear:
				return p
	return Vector2(cos(a), sin(a)) * r


# `store`: where a village's first granary stands (layout units), or INF.
func _early(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, f: Array, unit: float, biome: int, rot: float,
		store := Vector2.INF) -> void:
	var home: int = g["home"]
	var cell: int = g["cell"]
	var id: int = g["id"]
	var ca := cos(rot)
	var sa := sin(rot)
	var metres := PLAN_PER_M
	if home != Home.VILLAGE:
		var n := 2 if home == Home.BAND else 3
		var shelter := "dwellings/brush_shelter"
		if g["insulated"]:
			shelter = "early/banked"
		elif biome == 8 or biome == 9:
			shelter = "dwellings/bark_lean_to"
		for k in n:
			var a := rot + 1.2 + k * TAU / float(n + 1)
			var r := 5.9 * metres
			var it := _item(shelter, c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id + k, SWAY)
			it.face = c
			items.append([chunk, it])
		if home == Home.CAMP:
			var key := "early/cache" if float(g["stores_years"]) >= 0.08 else "early/cache_empty"
			items.append([chunk, _item(key, c, f, ca * CAMP_STORE, sa * CAMP_STORE, unit, rot, cell, biome, id, 0)])
	if g["hearth"]:
		var off := -2.0 if int(g["level"]) >= 3 or g.get("seat", false) else 0.0
		items.append([chunk, _item("early/hearth", c, f, ca * off, sa * off, unit * 1.18, rot, cell, biome, id, HEARTH)])
	var provision: int = g["provision"]
	if provision != Provision.NONE:
		var model: String = ["", "gather", "fish", "herd", "carry", "carry"][provision]
		var to_store := provision == Provision.STORED or provision == Provision.RECOVERED
		var destination := Vector2(ca, sa) * CAMP_STORE if to_store and home == Home.CAMP else Vector2.ZERO
		if to_store and home == Home.VILLAGE and store != Vector2.INF:
			destination = store
		var start := destination + (Vector2(ca, sa) if destination == Vector2.ZERO else -destination.normalized()) * 2.8 * metres
		var person := _item("early/" + model, c, f, start.x, start.y + 1.3 * metres, unit, rot, cell, biome, id, WALK)
		person.face = _offset(c, f, destination.x, destination.y)
		items.append([chunk, person])


# --- Ruins That Remain: every mark is a place someone left, drawn as what it has become ---------------
#
# One slot a ruin (cell, year, kind), so a ruin ageing lays out only itself. The houses are the models of
# the people's wall material at the stage the simulation gives (fresh, weathered, overgrown, a mound, a
# trace), a few of them (its homes) laid out like the village was; the cause leaves its piece (scorch
# and breach after a fire, silt and a watermark after a flood, the emptied granary after a raid); what
# outlasts houses (a road bed toward the nearest living place or ruin, field and terrace banks, canal
# beds, landing posts or a dry landing, a ring wall) is drawn by the works' own, slower stage and thins
# and flattens as it ages. The age fraction in the flags is the progress through the stage: the shader
# settles and greys the model as it runs, so a stage turns into the next without a jump.
const RUIN := 32768                 # scenery.gdshader: a ruin's model (kind 3), the age fraction its progress
const RUIN_MATERIALS := ["daub", "timber", "mudbrick", "stone"]
const RUIN_STAGES := ["fresh", "weathered", "overgrown"]
const RUIN_HOMES_MAX := 8
const RUIN_NEAR_UNITS := 40.0       # a living place this near (layout units) shapes where a ruin's footings stand
const RUIN_ROAD_UNITS := 45.0       # and a road bed is drawn toward a place no farther than this
const WORK_ROAD := 1
const WORK_FIELDS := 2
const WORK_TERRACES := 4
const WORK_CANAL := 8
const WORK_LANDING := 16
const WORK_WALL := 32


static func ruin_key(m: Dictionary) -> String:
	return "%d_%d_%d" % [int(m.get("cell", -1)), int(float(m.get("years", 0.0))), int(m.get("kind", 0))]


static func _job_rank(kind: String) -> int:
	return 2 if kind == "roads" else (1 if kind == "ruin" else 0)


# The bearing toward water within a few units of a landing, or INF where there is none (the river
# has moved, or never came this way): the water lies at the radius the posts stand short of.
func _ruin_water(at: Vector3, f: Array) -> Array:
	var dirs := PackedVector3Array()
	var radii := [3.0, 5.0, 7.0]
	for i in 8:
		for r in radii:
			dirs.append(_offset(at, f, cos(TAU * i / 8.0) * r, sin(TAU * i / 8.0) * r))
	var dry := _dry_points(dirs, 0.0)
	for i in 8:
		for k in radii.size():
			var d := dirs[i * radii.size() + k]
			if dry[i * radii.size() + k] == 0 or float(_ctx.sim.river_clearance(d)) < 1.2 * PLACE_SCALE:
				return [TAU * i / 8.0, float(radii[k])]
	return [INF, 0.0]


func _ruin(m: Dictionary, rank: int, stood: Vector3, items: Array, biomes: PackedByteArray, unit: float, list: Array) -> void:
	if not _ctx.sim.knows_place(stood):
		return
	var cell := int(m.get("cell", 0))
	var level := clampi(int(m.get("level", 1)), 0, 3)
	var n := clampi(int(m.get("homes", 3)), 2, RUIN_HOMES_MAX)
	var ring := 1.55 + 0.24 * float([1, 4, 7, 11][level])      # the village's own ring for its size
	var extent := ring * 1.24 + 0.9
	var rot := _hash(cell, 3) * TAU
	var known: Array = _ctx.known
	var placement: Dictionary = _ctx.sim.ruin_placement(stood, cell, rank, extent, rot,
		m.get("toward_direction", Vector3.ZERO), _planet_km, PLACE_SCALE, (int(m.get("works", 0)) & WORK_ROAD) != 0,
		RUIN_NEAR_UNITS, RUIN_ROAD_UNITS, known[0], known[1], _ctx.exag)
	if _interrupted():
		return
	var at: Vector3 = placement.at
	var f := RegionView.frame_at(at)
	var biome := SceneryView._biome(biomes, cell)
	if biome < 0:
		biome = 8
	var rk := ruin_key(m)
	_new_ruins[rk] = at
	var chunk := _chunk(at, {}, false)
	list.append(chunk)
	var stage := clampi(int(m.get("stage", 0)), 0, 4)
	var st := clampf(float(m.get("stage_t", 0.0)), 0.0, 0.97)
	var wstage := clampi(int(m.get("works_stage", 0)), 0, 4)
	var wp := clampf((float(wstage) + float(m.get("works_stage_t", 0.0))) / 5.0, 0.0, 0.97)   # the works' progress through all five
	var pid := int(m.get("people", -1))
	var cause := int(m.get("cause", 0))
	var burned := bool(m.get("burned", false))
	var works := int(m.get("works", 0))
	var wfl := float(RUIN) + wp
	var seed0 := cell * 131 + int(float(m.get("years", 0.0)))
	# Houses: the people's material at the stage the simulation gives; mounds, then a fading trace.
	var fl := float(RUIN) + st + (float(BURNED) if burned and stage == 0 else 0.0)
	var house := ""
	var hs := 1.0
	if stage <= 2:
		house = "ruins/%s_%s" % [RUIN_MATERIALS[clampi(int(m.get("material", 0)), 0, 3)], RUIN_STAGES[stage]]
	elif stage == 3:
		house = "ruins/mound"
		hs = 1.0 - 0.25 * st
	elif st < 0.85:
		house = "ruins/mound"
		hs = 0.7 * (1.0 - st / 0.85)
		fl = float(RUIN) + 0.97
	if house != "" and SceneryAssets.has(house + "/LOD0"):
		for k in n:
			var a := rot + TAU * (float(k) + 0.35 * _hash(cell, k + 7)) / n
			var r := ring * (0.82 + 0.42 * _hash(cell, k + 31))
			var it := _item(house, at, f, cos(a) * r, sin(a) * r, unit * hs * lerpf(0.92, 1.08, _hash(cell, k)), 0.0, cell, biome, seed0 + k, fl)
			it.face = at
			items.append([chunk, _styled(it, pid)])
	# What the ending left: only while the houses still stand to show it.
	var age3 := clampf((float(stage) + st) / 3.0, 0.0, 0.97)
	var cfl := float(RUIN) + age3
	if stage <= 2:
		if burned:
			items.append([chunk, _item("ruins/scorch", at, f, 0.0, 0.0, unit, rot, cell, biome, seed0 + 41, cfl)])
			if n >= 5:
				for j in 2:
					var a := rot + 1.1 + PI * j
					items.append([chunk, _item("ruins/scorch", at, f, cos(a) * ring * 0.75, sin(a) * ring * 0.75, unit * 0.9, a, cell, biome, seed0 + 43 + j, cfl)])
		if cause == 0 and level >= 1:
			var a := rot + PI + 0.65
			items.append([chunk, _item("ruins/granary_empty", at, f, cos(a) * (ring + 0.95), sin(a) * (ring + 0.95), unit, a, cell, biome, seed0 + 47, cfl)])
		if cause == 2:
			# Silt on the river's side: away from where the village moved to.
			var toward: Vector3 = m.get("toward_direction", Vector3.ZERO)
			var away := rot
			if toward != Vector3.ZERO:
				var d := at - toward
				away = atan2(d.dot(f[1]), d.dot(f[2]))
			for j in 1 + int(n >= 4) + int(n >= 7):
				var a := away + (float(j) - 0.5 * float(int(n >= 4) + int(n >= 7))) * 0.75
				items.append([chunk, _item("ruins/silt_fan", at, f, cos(a) * (ring * 0.8 + 0.4), sin(a) * (ring * 0.8 + 0.4), unit * lerpf(0.9, 1.15, _hash(cell, j + 5)),
					away + PI * 0.5, cell, biome, seed0 + 53 + j, cfl)])
	# What outlasts the houses, thinning as it ages (the works' own stage).
	if works == 0 or (wstage == 4 and float(m.get("works_stage_t", 0.0)) > 0.8):
		return
	var keep := 1.0 - 0.6 * wp
	if (works & WORK_ROAD) != 0:
		var b: float = placement.way
		if b != INF:
			for i in clampi(roundi(5.0 * keep), 2, 5):
				var r := extent + 0.6 + float(i) * 1.2
				items.append([chunk, _item("ruins/road_bed", at, f, cos(b) * r, sin(b) * r, unit, b, cell, biome, seed0 + 60 + i, wfl)])
	if (works & (WORK_FIELDS | WORK_TERRACES)) != 0:
		var terraced := (works & WORK_TERRACES) != 0
		var count := clampi(roundi(float(3 + level) * keep), 2, 6)
		for k in count:
			var a := rot + 0.7 + TAU * (float(k) + 0.4 * _hash(cell, k + 71)) / count
			var r := extent + 1.4 + 0.9 * _hash(cell, k + 91)
			var key := "ruins/terrace_bank" if terraced and (k % 2 == 0 or (works & WORK_FIELDS) == 0) else "ruins/field_bank"
			items.append([chunk, _item(key, at, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, seed0 + 70 + k, wfl)])
	if (works & WORK_CANAL) != 0:
		for j in 2:
			var a := rot + 0.4 + 2.1 * j
			for k in clampi(roundi(3.0 * keep), 1, 3):
				var r := extent + 0.6 + float(k) * 1.2
				items.append([chunk, _item("ruins/canal_bed", at, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, seed0 + 80 + j * 4 + k, wfl)])
	if (works & WORK_LANDING) != 0:
		var water := _ruin_water(at, f)
		var wa: float = water[0]
		if wa != INF:
			var wr := maxf(float(water[1]) - 1.0, extent * 0.8)
			items.append([chunk, _item("ruins/landing_posts", at, f, cos(wa) * wr, sin(wa) * wr, unit, wa + PI * 0.5, cell, biome, seed0 + 90, wfl)])
		else:
			# The water has gone from its landing.
			var a := rot + 1.0
			items.append([chunk, _item("ruins/dry_landing", at, f, cos(a) * (extent + 0.6), sin(a) * (extent + 0.6), unit, a + PI * 0.5, cell, biome, seed0 + 91, wfl)])
	if (works & WORK_WALL) != 0 and int(m.get("material", 0)) == 3:
		# A stone wall's collapsed courses stay; a palisade's timber has rotted away (nothing to draw).
		for k in clampi(roundi(4.0 * keep), 2, 4):
			var a := rot + 0.5 + TAU * float(k) / 4.0
			items.append([chunk, _item("ruins/collapsed_wall", at, f, cos(a) * extent * 0.95, sin(a) * extent * 0.95, unit, a + PI * 0.5, cell, biome, seed0 + 95 + k, wfl)])


# Harbours where sea routes make landfall, owned by the core's resolved port groups:
# busy while any sea route through the landing is open, idle/storm-closed when stopped.
func _harbours(items: Array, stretches: Array, biomes: PackedByteArray, unit: float, list: Array) -> void:
	var landings := {}
	var ids := PackedInt32Array()
	for landing in _ctx.sim.get_sea_landings():
		if (_ctx.focus as Vector3).distance_to(landing.land) * _planet_km <= DETAIL_KM:
			landings[landing.cell] = landing
			ids.append(landing.group_id)
	var by_id := {}
	for entry in _ctx.sim.get_groups_for_layout(ids):
		by_id[entry.group.id] = entry.group
		_ctx.activity[entry.group.id] = entry.activity
	if landings.is_empty():
		return
	# Try parallel approaches around a river mouth. A quay needs dry
	# ground on the landward side and enough room to clear the channel.
	const COAST_PROBES := 48
	const COAST_OFFSETS_KM := [0.0, -0.18, 0.18, -0.5, 0.5, -1.0, 1.0, -1.8, 1.8, -3.0, 3.0]
	const STEEP_M := 26.0  # drawn metres the ground may climb in the first 90 m from a harbour's water
	var known: Array = _ctx.known
	for key in landings:
		if _interrupted():
			return
		var e: Dictionary = landings[key]
		var g: Dictionary = by_id.get(e.group_id, {})
		var start: Vector3 = _site_of(g) if not g.is_empty() else e.land
		var sea: Vector3 = e.sea
		var across := start.cross(sea).normalized()
		var shore := Vector3.ZERO
		var climb := INF     # of the lowest shore found: a harbour lies on a beach, not under a cliff
		for km: float in COAST_OFFSETS_KM:
			var offset := across * (km / _planet_km)
			var dirs := PackedVector3Array()
			for i in COAST_PROBES:
				dirs.append((start.slerp(sea, float(i) / (COAST_PROBES - 1)) + offset).normalized())
			var dry := _dry_points(dirs, -DRY_MIN_M)
			for i in range(1, COAST_PROBES):
				if dry[i - 1] == 0 or dry[i] == 1:
					continue
				var bank := dirs[i - 1]
				var offshore := dirs[i]
				for step in 15:
					var mid := (bank + offshore).normalized()
					if _dry_points(PackedVector3Array([mid]), -DRY_MIN_M)[0]:
						bank = mid
					else:
						offshore = mid
				var approach := bank.slerp(dirs[0], minf(1.0, 0.04 / maxf(bank.angle_to(dirs[0]) * _planet_km, 0.04)))
				if float(_ctx.sim.river_clearance(bank)) >= 0.025 and float(_ctx.sim.river_clearance(approach)) >= 0.025:
					var behind := bank.slerp(dirs[0], minf(1.0, 0.09 / maxf(bank.angle_to(dirs[0]) * _planet_km, 0.09)))
					var rise: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], PackedVector3Array([bank, behind]), _ctx.exag, true)
					var up_m := (rise[1].length() - rise[0].length()) * _planet_km * 1000.0 if rise.size() == 2 else 0.0
					if up_m < climb:
						climb = up_m
						shore = bank
				break
			if climb < STEEP_M:
				break
		if shore == Vector3.ZERO:
			continue
		var f := RegionView.frame_at(shore)
		var to_sea: Vector3 = (e["sea"] as Vector3) - shore
		var toward := Vector2(to_sea.dot(f[2]), to_sea.dot(f[1])).normalized()
		var probes := PackedVector3Array([_offset(shore, f, -1.2, 0.0), _offset(shore, f, 1.2, 0.0),
			_offset(shore, f, 0.0, -1.2), _offset(shore, f, 0.0, 1.2)])
		var relief: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], probes, _ctx.exag, true, 0.0, false)
		if relief.size() == 4:
			var downhill := Vector2(relief[0].length() - relief[1].length(), relief[2].length() - relief[3].length())
			if downhill.length_squared() > 1e-16:
				toward = downhill.normalized()
		if toward == Vector2.ZERO:
			continue
		var test_start := _offset(shore, f, -toward.x * 0.72, -toward.y * 0.72)
		var test_end := _offset(shore, f, toward.x * 1.08, toward.y * 1.08)
		if _dry_points(PackedVector3Array([test_start, test_end]), -DRY_MIN_M) != PackedByteArray([1, 0]):
			continue
		var id := int(g.get("id", key))
		var chunk := _chunk(shore, {}, false)
		list.append(chunk)
		var cell: int = key
		var biome := SceneryView._biome(biomes, cell)
		if biome < 0:
			biome = 8
		var act: Dictionary = _ctx.get("activity", {}).get(id, {})
		_harbour(items, stretches, chunk, id, g, shore, f, toward, e, unit, cell, biome, act, known)


func _harbour(items: Array, stretches: Array, chunk: Dictionary, id: int, g: Dictionary, c: Vector3, f: Array,
		toward: Vector2, e: Dictionary, unit: float, cell: int, biome: int, act: Dictionary, known: Array) -> void:
	var side := Vector2(-toward.y, toward.x)
	var busy := bool(e["busy"])
	var craft := craft_tier(g) if not g.is_empty() else 1
	var storm_closed := (not busy) and (bool(e["storm_closed"]) or bool(act.get("sea_closed_by_storm", false)))
	var amount := float(e["amount"])
	_ports[id] = "busy" if busy else "idle"

	# Anchors relative to coastline (shore at 0, seaward +toward).
	var shore_pt := toward * 0.15
	var quay_xy := -toward * 0.30
	var quay_pt := _offset(c, f, quay_xy.x, quay_xy.y)
	# Its 10 m deck extends 5 m either way. Overlap the quay's seawall.
	var pier_xy := toward * 0.57
	var pier_tip := _offset(c, f, toward.x * 1.17, toward.y * 1.17)
	var wh_xy := quay_xy - toward * 1.25 + side * 1.2
	var wh_pt := _offset(c, f, wh_xy.x, wh_xy.y)
	# Probe which side of the quay is drier for the boathouse & storm beached boats.
	var bh_l := quay_xy - toward * 1.15 - side * 1.2
	var bh_r := quay_xy - toward * 0.95 + side * 2.85
	var probe_dirs := PackedVector3Array([
		_offset(c, f, bh_l.x, bh_l.y),
		_offset(c, f, bh_r.x, bh_r.y),
		_offset(c, f, (shore_pt - toward * 1.0 - side * 0.95).x, (shore_pt - toward * 1.0 - side * 0.95).y),
		_offset(c, f, (shore_pt - toward * 1.1 + side * 0.95).x, (shore_pt - toward * 1.1 + side * 0.95).y),
	])
	var p_dry := _dry_points(probe_dirs, 0.0)
	var bh_xy := bh_l if p_dry[0] == 1 or p_dry[1] == 0 else bh_r
	var beach_sign := -1.0 if p_dry[2] == 1 else (1.0 if p_dry[3] == 1 else -1.0)
	var crane_xy := quay_xy + toward * 0.28 + side * 0.72

	# 1. Permanent harbour infrastructure (never disappears during storms).
	var quay := _item("dock/quay", c, f, quay_xy.x, quay_xy.y, unit * 1.0, 0.0, cell, biome, id, 0.0)
	_face_neg_z(quay, quay.dir, _offset(c, f, quay_xy.x + toward.x, quay_xy.y + toward.y))
	items.append([chunk, quay, true])

	var pier := _item("dock/pier", c, f, pier_xy.x, pier_xy.y, unit * 1.05, 0.0, cell, biome, id + 1, 0.0)
	pier.face = pier_tip
	# Use a common deck elevation for the overlapping meshes.
	var deck_points: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1],
		PackedVector3Array([quay.dir, pier.dir]), _ctx.exag, true)
	if deck_points.size() == 2:
		pier.trim_height = deck_points[0].length() - deck_points[1].length() - 0.18 * unit
	items.append([chunk, pier, true])

	for k in 3:
		var p := shore_pt + toward * (0.45 + 0.7 * k) + side * 0.34
		items.append([chunk, _item("harbour_props/dock_post", c, f, p.x, p.y, unit * 1.2, 0.0, cell, biome, k, 0.0), true])
		var p2 := shore_pt + toward * (0.45 + 0.7 * k) - side * 0.34
		items.append([chunk, _item("harbour_props/dock_post", c, f, p2.x, p2.y, unit * 1.2, 0.0, cell, biome, k + 5, 0.0), true])

	var bh := _item("dock/boathouse", c, f, bh_xy.x, bh_xy.y, unit * 0.95, 0.0, cell, biome, id + 2, float(INHABITED if busy else 0))
	_face_neg_z(bh, bh.dir, pier_tip)
	items.append([chunk, bh, false])

	var wh := _item("warehouse/" + ("settled" if busy else "worn"), c, f, wh_xy.x, wh_xy.y, unit * 0.96, 0.0, cell, biome, id, float(INHABITED if busy else 0))
	wh.face = quay_pt
	items.append([chunk, wh, false])

	# Ambient coastal dressing (explicitly non-economic).
	var net_xy := bh_xy - side * 0.95 + toward * 0.25
	items.append([chunk, _item("town_props/drying_net", c, f, net_xy.x, net_xy.y, unit * 1.0, atan2(toward.x, toward.y), cell, biome, id + 3, float(SWAY)), false])
	var lan_xy := quay_xy - toward * 0.65 - side * 0.55
	var qlan := _item("town_props/lantern", c, f, lan_xy.x, lan_xy.y, unit * 1.15, 0.0, cell, biome, id + 4, float(LANTERN))
	_face_neg_z(qlan, qlan.dir, quay_pt)
	items.append([chunk, qlan, false])
	items.append([chunk, _item("harbour_props/rope_coil", c, f, (quay_xy - side * 0.65).x, (quay_xy - side * 0.65).y, unit * 1.15, 0.4, cell, biome, id + 5, 0.0), true])

	# 2. Economic harbour state: active unloading crane + bobbing boats + port goods vs storm stillness.
	var pin_arr: PackedFloat64Array = act.get("port_sea_in", PackedFloat64Array())
	var pout_arr: PackedFloat64Array = act.get("port_sea_out", PackedFloat64Array())
	var port_flow := _sum_arr(pin_arr) + _sum_arr(pout_arr)
	if busy:
		var used := int(g.get("practices", 0))
		var crane_key := "transport/treadwheel_crane" if used & (1 << IRON) and used & (1 << WHEEL) else "dock/crane"
		var crane := _item(crane_key, c, f, crane_xy.x, crane_xy.y, unit * 1.0, 0.0, cell, biome, id + 6, float(SWAY))
		crane.lift_m = 0.55
		_face_neg_z(crane, crane.dir, _offset(c, f, crane_xy.x + toward.x, crane_xy.y + toward.y))
		items.append([chunk, crane, true])
		var n_boats := clampi(1 + int(log(1.0 + maxf(amount, port_flow)) / log(10.0)), 1, 4)
		for k in n_boats:
			var bp := shore_pt + toward * (0.65 + 0.52 * k) + side * (0.78 if k % 2 == 0 else -0.78)
			var bkey := odd_boat(harbour_boat("boats/moored", craft, biome, k, _hash(id, k + 307), used), _ctx.otherworld, biome,
				_hash(id, k + 331), _hash(id, k + 353))
			var b := _item(bkey, c, f, bp.x, bp.y, unit * float(BOAT_SCALE.get(bkey, 1.1)), 0.0, -1, biome, id + k, float(BOB))
			b.face = _offset(c, f, bp.x + toward.x, bp.y + toward.y)
			b.lift_m = 0.2
			items.append([chunk, b, true])
		# Stage real imported / exported cargo on the stone quay apron.
		var cargo_keys: Array = []
		for gk in [3, 5, 4]:
			var flow_g := (float(pin_arr[gk]) if gk < pin_arr.size() else 0.0) + (float(pout_arr[gk]) if gk < pout_arr.size() else 0.0)
			if flow_g > 0.5 or (int(e.goods_mask) & (1 << gk)) != 0:
				cargo_keys.append(String(GOOD_IMPORT_KEYS.get(gk, "cargo/salt_import")))
		if (float(pin_arr[2]) if pin_arr.size() > 2 else 0.0) + (float(pout_arr[2]) if pout_arr.size() > 2 else 0.0) > 0.5 or (int(e.goods_mask) & (1 << 2)) != 0:
			cargo_keys.append("cargo/fish_local")
		if cargo_keys.is_empty():
			cargo_keys = ["cargo/salt_import", "cargo/fiber_import"]
		for k in mini(cargo_keys.size(), 3):
			var qxy := quay_xy - toward * 0.12 + side * ((k - 1) * 0.42 - 0.15)
			var cg := _item(cargo_keys[k], c, f, qxy.x, qxy.y, unit * 1.0, float(k) * 0.5, cell, biome, id + 20 + k, 0.0)
			cg.lift_m = 0.62
			items.append([chunk, cg, true])
		if port_flow > 0.5 or amount > 1.0:
			for k in (2 if port_flow > 50.0 else 1):
				var wxy := quay_xy - toward * 0.28 + side * (-0.35 + k * 0.65)
				var dw := _item("people/worker", c, f, wxy.x, wxy.y, unit * 1.1, 0.0, -1, biome, id + 30 + k, 0.0)
				dw.lift_m = 0.62
				_face_neg_z(dw, dw.dir, pier_tip)
				items.append([chunk, dw, true])
			var hxy := quay_xy - toward * 0.35 + side * 0.55
			var ckey := harbour_cart(craft, biome)
			var hc := _item(ckey, c, f, hxy.x, hxy.y, unit * (0.8 if ckey == "vehicles/ox_cart" else 1.05), 0.0, -1, biome, id + 35, 0.0)
			hc.lift_m = 0.62
			_face_neg_z(hc, hc.dir, wh_pt)
			items.append([chunk, hc, true])
	else:
		# Storm-closed / idle: zero crane, zero bobbing boats, boats drawn ashore tilted & still, empty skids on quay.
		for k in 2:
			var bp := shore_pt - toward * (1.05 + 0.35 * k) + side * beach_sign * (0.95 + 0.65 * k)
			var bkey := odd_boat(harbour_boat("boats/rowing" if k == 0 else "boats/moored", craft, biome, k + 1, _hash(id, k + 307),
				int(g.get("practices", 0))),
				_ctx.otherworld, biome, _hash(id, k + 331), _hash(id, k + 353))
			var b := _item(bkey, c, f, bp.x, bp.y, unit, 0.0, -1, biome, id + k, 0.0)
			b.face = _offset(c, f, bp.x + side.x * beach_sign, bp.y + side.y * beach_sign)
			b.tilt = 0.22
			items.append([chunk, b, false])
		var sk := _item("cargo/empty_skids", c, f, (quay_xy - toward * 0.1).x, (quay_xy - toward * 0.1).y, unit * 1.0, 0.2, cell, biome, id + 40, 0.0)
		sk.lift_m = 0.62
		items.append([chunk, sk, true])

	# 3. The first boardwalk joins the deck to verified dry ground.
	var dock_road := PackedVector3Array()
	var landing := Vector3.ZERO
	for setback: float in [1.26, 1.74, 2.7, 3.9, 0.72]:
		# The shortest option is the dry point verified at siting.
		var xy := -toward * setback
		var candidate := _offset(c, f, xy.x, xy.y)
		if _dry_points(PackedVector3Array([candidate]), -DRY_MIN_M)[0] and float(_ctx.sim.river_clearance(candidate)) > 0.003:
			landing = candidate
			break
	if landing != Vector3.ZERO:
		var ramp: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1],
			PackedVector3Array([quay_pt, landing]), _ctx.exag, true)
		if ramp.size() == 2:
			# Boardwalk top is 0.14 m above its model origin.
			_ramp(stretches, chunk, ramp[0] + quay_pt * (0.65 - 0.14) * unit, ramp[1], unit, biome, _hash(id, 77))
			dock_road = PackedVector3Array([quay_pt, landing])
	if not g.is_empty() and not dock_road.is_empty():
		var town := _nearest_corner(id, landing, _site_of(g))
		var known_road := _dry_approach(landing, town, landing.angle_to(town) * _planet_km)
		if not known_road.is_empty():
			# Up from the shore it is a path that people on foot and with loads can climb.
			var road_dirs := _climb(known_road)
			dock_road.append_array(road_dirs.slice(1))
			var road_u := SceneryAssets.KM_PER_M / _planet_km
			# (it begins under the last boards, where its own thin end does not show)
			var harbour_run := PackedVector3Array([landing.move_toward(quay_pt, minf(2.6 * unit, 0.5 * landing.distance_to(quay_pt))).normalized(), road_dirs[0]])
			for s in road_dirs.size() - 1:
				if _road_over_river(_ctx.sim, road_dirs[s], road_dirs[s + 1], 0.0023 / _planet_km):
					var span := _river_span(road_dirs[s], road_dirs[s + 1], 24)
					if span.size() == 2:
						var ends: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], span, _ctx.exag, true)
						if ends.size() == 2:
							harbour_run.append(span[0])
							_harbour_way(chunk, harbour_run, known)
							stretches.append([chunk, "ways/bridge", ends[0], ends[1], road_u, 14.0, 0.95, biome, _hash(id * 131 + s, 79), 0.0])
							harbour_run = PackedVector3Array([span[1]])
				harbour_run.append(road_dirs[s + 1])
			_harbour_way(chunk, harbour_run, known)

	_port_layouts[id] = {
		"port_shore": c,
		"quay_pos": quay_pt,
		"pier_tip": pier_tip,
		"quay_warehouse_pos": wh_pt,
		"dock_road": dock_road,
		"busy_port": busy,
		"storm_closed": storm_closed,
		"port_sea_in": pin_arr,
		"port_sea_out": pout_arr,
	}


# The corner of town `id`'s streets nearest `at`, or `site` where it has none.
func _nearest_corner(id: int, at: Vector3, site: Vector3) -> Vector3:
	var best := site
	for corner: Vector3 in (_town_ways[id][1] if _town_ways.has(id) else PackedVector3Array()):
		if corner.distance_squared_to(at) < best.distance_squared_to(at):
			best = corner
	return best


# A boardwalk in short lengths from the deck to the shore, none of them lower than the ground beneath it.
func _ramp(stretches: Array, chunk: Dictionary, deck: Vector3, shore: Vector3, unit: float, biome: int, seed_value: float) -> void:
	const HALF_M := 0.9
	var pieces := clampi(ceili(deck.distance_to(shore) / (3.0 * unit)), 1, 12)
	var side := deck.cross(shore).normalized() * HALF_M * unit
	var line := PackedVector3Array()
	var under := PackedVector3Array()   # at each joint, and half way along each length
	for i in 2 * pieces + 1:
		var p := deck.lerp(shore, 0.5 * i / pieces)
		if i % 2 == 0:
			line.append(p)
		under.append_array([(p - side).normalized(), p.normalized(), (p + side).normalized()])
	var known: Array = _ctx.known
	var ground: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], under, _ctx.exag, true)
	if ground.size() != under.size():
		return
	var least := PackedFloat64Array()
	for i in 2 * pieces + 1:
		least.append(maxf(ground[3 * i].length(), maxf(ground[3 * i + 1].length(), ground[3 * i + 2].length())) + 0.05 * unit)
	for i in pieces + 1:
		line[i] = line[i].normalized() * maxf(line[i].length(), least[2 * i])
	for i in pieces:
		var short := least[2 * i + 1] - 0.5 * (line[i].length() + line[i + 1].length())
		if short > 0.0:
			line[i] += line[i].normalized() * short
			line[i + 1] += line[i + 1].normalized() * short
	for i in pieces:
		stretches.append([chunk, "town_props/boardwalk", line[i], line[i + 1], unit, 8.0, 0.0, biome, seed_value, 0.0])


func _harbour_way(chunk: Dictionary, run: PackedVector3Array, known: Array) -> void:
	if run.size() < 2:
		return
	var pts: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], run, _ctx.exag, true)
	if pts.size() == run.size():
		_append_road_ribbon(chunk, _follow_ground(pts, known), 1.6, true, 0.92, true, true)


# The way up from a harbour. Where the ground beside the shore is too steep to walk straight up, the path goes
# back and forth across the slope, no steeper than CLIMB, until it comes out on easy ground and joins `road`.
func _climb(road: PackedVector3Array) -> PackedVector3Array:
	const CLIMB := 0.42       # metres up, as drawn, for a metre along
	const STEP_M := 6.0
	const LEG_M := 42.0       # across the slope before it turns
	const EASY_M := 66.0
	const MOST := 260
	const LOOK_M := 5.0
	var known: Array = _ctx.known
	var m_per := _planet_km * 1000.0
	var f := RegionView.frame_at(road[0])
	var to_dir := func(p: Vector2) -> Vector3: return (road[0] + ((f[2] as Vector3) * p.x + (f[1] as Vector3) * p.y) / m_per).normalized()
	var flat := func(d: Vector3) -> Vector2: return Vector2((d - road[0]).dot(f[2]), (d - road[0]).dot(f[1])) * m_per
	var threshold := float(_ctx.sea) + DRY_MIN_M * 0.5
	var out := PackedVector3Array([road[0]])
	var p := Vector2.ZERO
	var easy := 0.0
	var turn := 1.0
	var leg := 0.5 * LEG_M
	for _i in MOST:
		# Where the straight road is at least a little way ahead of here.
		var next := road.size() - 1
		for k in range(1, road.size()):
			if (flat.call(road[k]) as Vector2).length() > p.length() + 30.0:
				next = k
				break
		var goal: Vector2 = flat.call(road[next])
		if easy >= EASY_M or p.distance_to(goal) < 2.0 * STEP_M:
			out.append_array(road.slice(next))
			return out if out.size() > 1 else road
		var ahead := (goal - p).normalized()
		var look := PackedVector3Array()
		for o: Vector2 in [Vector2.ZERO, Vector2(LOOK_M, 0), Vector2(-LOOK_M, 0), Vector2(0, LOOK_M), Vector2(0, -LOOK_M)]:
			look.append(to_dir.call(p + o))
		var seen: Array = _ctx.sim.land_samples(known[0], known[1], look, _ctx.exag)
		var r: PackedFloat64Array = seen[2]
		if r.size() != 5:
			return road
		var slope := Vector2(r[1] - r[2], r[3] - r[4]) * m_per / (2.0 * LOOK_M)
		var steep := slope.length()
		var way := ahead
		if absf(ahead.dot(slope)) > CLIMB:
			easy = 0.0
			var up := slope / steep * signf(ahead.dot(slope))
			var along := sqrt(1.0 - (CLIMB / steep) * (CLIMB / steep))
			if leg >= LEG_M:
				turn = -turn
				leg = 0.0
			way = up * (CLIMB / steep) + up.orthogonal() * along * turn
			# Not into the water, nor a river.
			for _side in 2:
				var there: Vector3 = to_dir.call(p + way * 2.0 * STEP_M)
				var height: PackedFloat32Array = _ctx.sim.land_samples(known[0], known[1], PackedVector3Array([there]), _ctx.exag)[1]
				if height.size() == 1 and height[0] >= threshold and float(_ctx.sim.river_clearance(there)) > 0.004:
					break
				turn = -turn
				leg = 0.0
				way = up * (CLIMB / steep) + up.orthogonal() * along * turn
			leg += STEP_M * along
		else:
			easy += STEP_M
		p += way * STEP_M
		out.append(to_dir.call(p))
	return road   # no way up: straight on, as the ground lies


# Pick a continuous dry approach; avoid leaving disconnected road pieces
# when an inlet cuts the straight-line path.
func _dry_approach(landing: Vector3, site: Vector3, dist_km: float) -> PackedVector3Array:
	if dist_km < 0.004 or dist_km > 34.0:
		return PackedVector3Array()
	var steps := clampi(ceili(dist_km / 0.06), 2, 120)
	var side := landing.cross(site).normalized()
	# Probe each midpoint as well as the eventual mesh endpoints.
	for bend: float in [0.0, 0.08, -0.08, 0.18, -0.18, 0.32, -0.32]:
		var samples := PackedVector3Array()
		for i in 2 * steps + 1:
			var t := float(i) / (2.0 * steps)
			samples.append((landing.slerp(site, t) + side * (bend * dist_km / _planet_km) * sin(t * PI)).normalized())
		if _dry_points(samples, -DRY_MIN_M).has(0):
			continue
		var road := PackedVector3Array()
		for i in range(0, samples.size(), 2):
			road.append(samples[i])
		return road
	return PackedVector3Array()


func _place_stretches(stretches: Array) -> void:
	for st in stretches:
		var chunk: Dictionary = st[0]
		var arr := _stretch_segment(st[2], st[3], float(st[4]), float(st[5]), float(st[6]), int(st[7]), float(st[8]), float(st[9]))
		if arr.is_empty():
			continue
		var store: Dictionary = chunk["items"]
		var k := String(st[1])
		var model: AABB = _model_bounds.get(k, AABB())
		var box := AssetClearance.transform_at(arr, 0) * model
		if k == "ways/paved" and st.size() < 11 and _road_blocked(_structure_solids, box, (st[2] + st[3]).normalized()):
			continue
		# Include the full bridge and its height, not just the centre of the harbour.
		var bounds := AABB(st[2], Vector3.ZERO).expand(st[3]).grow(2.0 / _planet_km)
		chunk["bounds"] = (chunk["bounds"] as AABB).merge(bounds)
		var prev: PackedFloat32Array = store.get(k, PackedFloat32Array())
		prev.append_array(SimCore.offset_instances(arr, -(chunk["centre"] as Vector3)))
		store[k] = prev


# A village building: the shader reads its food outlook by the group id, kept in the seed's integer part.
static func _fed(it: Item, id: int) -> Item:
	it.seed += float(id % (FOOD_W * FOOD_W))
	return it


# Peoples You Can Tell Apart: the item shows a people's colours (the seed's integer part is its id).
static func _styled(it: Item, people: int) -> Item:
	if people >= 0:
		it.seed += float(people % PEOPLE_ID_MOD)
		it.flags += float(STYLED)
	return it


# A building's model in its people's roof form: "hut/settled" -> "hut/settled_steep". The gable keeps
# the existing key; a form with no mesh yet falls back to the gable.
func _form(key: String, people: int) -> String:
	var form: int = _ctx.look.roof_form(people)
	if form <= PeopleLook.Roof.GABLE:
		return key
	var v: String = key + "_" + String(["", "steep", "flat", "round"][clampi(form, 0, 3)])
	return v if SceneryAssets.has(v + "/LOD0") else key


# A direction east (x) and north (y) of a place, in layout km (km at PLACE_SCALE).
func _offset(c: Vector3, f: Array, x: float, y: float) -> Vector3:
	return (c + ((f[2] as Vector3) * x + (f[1] as Vector3) * y) * PLACE_SCALE / _planet_km).normalized()


func _item(key: String, c: Vector3, f: Array, x: float, y: float, s: float, yaw: float, cell: int, biome: int, seed: int, flags: float) -> Item:
	var it := Item.new()
	it.key = key
	it.dir = _offset(c, f, x, y) if (x != 0.0 or y != 0.0) else c
	it.at = Vector2(x, y)
	# Pens contain animals authored at 1.3x, and figures are 2.4 m tall.
	var metres := SceneryAssets.KM_PER_M / _planet_km
	if key.begins_with("livestock_pen/"):
		metres /= 1.3
	elif key.begins_with("people/"):
		metres *= 0.73
	it.scale = minf(s, metres)
	it.face = Vector3.ZERO
	it.yaw = yaw
	it.cell = cell
	it.biome = biome
	it.seed = fposmod(float(seed) * 0.6180339, 1.0)
	it.flags = flags
	return it


const HALL_REACH_KM := 0.08


func _site_of(g: Dictionary) -> Vector3:
	return _ctx.sites.get(g.id, SocietyView.village_direction(g))


func _dry_site(c0: Vector3) -> Vector3:
	var c := c0
	if float(_ctx.sim.river_clearance(c0)) < HALL_REACH_KM:
		var dirs: PackedVector3Array = _ctx.sim.river_banks(c0, HALL_REACH_KM)
		var dry := _dry_points(dirs, 0.0)
		for i in dirs.size():
			if dry[i]:
				c = dirs[i]
				break
	return c


# Whether each point stands on land as the ground is drawn (above the sea by `margin_m`).
func _dry_points(dirs: PackedVector3Array, margin_m: float) -> PackedByteArray:
	var out := PackedByteArray()
	out.resize(dirs.size())
	if dirs.is_empty():
		return out
	var known: Array = _ctx.known
	var samples: Array = _ctx.sim.land_samples(known[0], known[1], dirs, _ctx.exag)
	var heights: PackedFloat32Array = samples[1]
	var threshold := float(_ctx.sea) + DRY_MIN_M + margin_m
	for i in heights.size():
		out[i] = int(heights[i] >= threshold)
	return out


func _remember_shelter(gid: int, items: Array) -> bool:
	for entry in items:
		var shelter: Item = entry[1]
		if shelter.key in SHELTERS:
			_camp_sites[gid] = {"dir": shelter.dir, "key": shelter.key + "/LOD0", "chunk": entry[0].id}
			return true
	return false


# A layout can be published several frames before its close models reach the GPU.
func shelter_drawn(gid: int) -> bool:
	if not camp_sites.has(gid):
		return false
	var camp: Dictionary = camp_sites[gid]
	var inst: MultiMeshInstance3D = _mmi.get(camp.key)
	return camp.chunk in _near and camp.key not in _pending_set and inst != null and inst.is_visible_in_tree() and inst.multimesh.instance_count > 0


func _fit_camp(original: Array, slot: String, chunk: Dictionary, g: Dictionary, c: Vector3, height: float,
		unit: float, biomes: PackedByteArray) -> Array:
	var district: int = _ctx.sim.cell_at(c)
	var tried := false
	for nearby in _camp_ground(c):
		if _ctx.sim.cell_at(nearby) != district:
			continue
		var trial := []
		_village(trial, chunk, g, nearby, height, unit, biomes, {})
		_solids.remove(slot)
		_structure_solids.remove(slot)
		tried = true
		var fitted := _on_land(trial, slot)
		if _remember_shelter(g.id, fitted):
			return fitted
	if tried:
		_solids.remove(slot)
		_structure_solids.remove(slot)
		return _on_land(original, slot)
	return original


# If every shelter failed the footprint checks, try nearby dry, flatter
# ground in the same district. Sample in one batch, nearest first.
func _camp_ground(c: Vector3) -> PackedVector3Array:
	var f := RegionView.frame_at(c)
	var dirs := PackedVector3Array()
	for i in range(1, 97):
		var angle := i * 2.399963
		var offset: Vector3 = (f[1] * cos(angle) + f[2] * sin(angle)) * (0.25 * sqrt(i) / _planet_km)
		for axis: Vector3 in [f[1], -f[1], f[2], -f[2]]:
			dirs.append((c + offset + axis * (0.01 / _planet_km)).normalized())
	var known: Array = _ctx.known
	var samples: Array = _ctx.sim.land_samples(known[0], known[1], dirs, _ctx.exag)
	var radii: PackedFloat64Array = samples[2]
	var sites := PackedVector3Array()
	for i in range(0, radii.size(), 4):
		var rise := Vector2(radii[i] - radii[i + 1], radii[i + 2] - radii[i + 3]).length()
		if rise * _planet_km < 0.002 and samples[1][i] > _ctx.sea + DRY_MIN_M:
			sites.append((dirs[i] + dirs[i + 1]).normalized())
			if sites.size() == 4:
				break
	return sites


# Fit the actual oriented base, including its corners and edge midpoints.
# Large slopes reject rigid land props rather than floating or burying them.
func _on_land(items: Array, slot: String) -> Array:
	var own_near := "n%s_-1" % slot.substr(1) if slot.begins_with("g") else ""   # laid round this place's far layer, and again after it
	if items.is_empty():
		return items
	var dirs := PackedVector3Array()
	var candidates: Array = []
	for entry in items:
		var it: Item = entry[1]
		if not _model_bounds.has(it.key):
			continue
		var model: AABB = _model_bounds[it.key]
		var basis := _item_basis(it)
		var start := dirs.size()
		var corners := PackedVector3Array()
		for corner in [Vector2(model.position.x, model.position.z), Vector2(model.end.x, model.position.z),
				Vector2(model.end.x, model.end.z), Vector2(model.position.x, model.end.z)]:
			var edge: Vector3 = (it.dir + basis.x * corner.x + basis.z * corner.y).normalized()
			corners.append(edge)
			dirs.append(edge)
		if _ctx.sim.river_covers_footprint(corners, 0.035):
			_refuse(it, "river")
			dirs.resize(start)
			continue
		for k in 4:
			dirs.append(dirs[start + k].slerp(dirs[start + (k + 1) % 4], 0.5))
		dirs.append(it.dir)
		candidates.append([entry, start, basis, model])
	var known: Array = _ctx.known
	# Wet vertices are raised to sea level for drawing. The shader uses
	# the original elevations to decide which part of the triangle is dry.
	var samples: Array = _ctx.sim.land_samples(known[0], known[1], dirs, _ctx.exag)
	var points: PackedVector3Array = samples[0]
	var heights: PackedFloat32Array = samples[1]
	# The ground's heights in doubles: float32 points differ by up to 0.4 m of rounding. Over a
	# building's footprint the sphere's own curve is a tenth of a millimetre.
	var radii: PackedFloat64Array = samples[2]
	var dry_min := float(_ctx.sea) + DRY_MIN_M
	candidates.sort_custom(func(a, b):
		var first: Item = a[0][1]
		var second: Item = b[0][1]
		return _placement_priority(first.key) < _placement_priority(second.key))
	var kept: Array = []
	for candidate in candidates:
		var entry: Array = candidate[0]
		var it: Item = entry[1]
		var i: int = candidate[1]
		if i + 8 >= points.size():
			continue
		var base := points[i + 8]
		it.anchor = base
		it.ground_r = radii[i + 8]
		var hi: float = -INF
		var lo: float = INF
		var dry := true
		for j in range(i, i + 9):
			dry = dry and heights[j] >= dry_min
			var height := radii[j] - radii[i + 8]
			hi = maxf(hi, height)
			lo = minf(lo, height)
		var model: AABB = candidate[3]
		var tree := it.key.begins_with("tree_")
		var levelled := _feet.has(it.key)
		var max_rel := maxf(model.size.y * it.scale * (0.75 if levelled else 0.55), 0.002 / _planet_km)
		if not dry or hi - lo > max_rel:
			_refuse(it, "steep" if dry else "wet")
			continue
		var grade_lim := PLINTH_MAX_GRADE if levelled else MAX_GRADE
		# What shows a place's ways (civic_works.py). Drains, posts and set stones reach below ground,
		# so they are bedded at their middle and follow any slope.
		var civic := it.key.begins_with("civicworks/") or it.key.begins_with("manufacture/")
		var sunk := civic and it.key.get_slice("/", 1) in BEDDED
		if not tree and not sunk and hi - lo > grade_lim * Vector2(model.size.x, model.size.z).length() * it.scale:
			_refuse(it, "steep")
			continue
		if not tree and not sunk and not levelled and hi - lo > RIGID_RELIEF * model.size.y * it.scale:
			_refuse(it, "steep")
			continue
		var basis: Basis = candidate[2]
		it.plinth = 0.0
		if tree:
			# A tree stands on its trunk, as SceneryView seats it: the origin at the ground under it,
			# sunk by TREE_SINK_M. Its roots (and a lower LOD's) reach below the origin to be buried,
			# so seating its lowest point on the ground would hold the trunk in the air.
			it.trim_height = -TREE_SINK_M * it.scale
		elif _feet.has(it.key) and not sunk:
			# Level: the base at the uphill ground, a plinth below it down into the downhill ground.
			var m := 1.0 / (_planet_km * 1000.0)
			var feet: Array = _feet[it.key]
			it.trim_height = hi - PLINTH_TOP_M * m - float(feet[1]) * it.scale
			if hi - lo > PLINTH_TOP_M * m:
				it.plinth = hi - lo + (PLINTH_FOOT_M - PLINTH_TOP_M) * m
		else:
			# Anything else rigid (a stone ring, a drive's fences, a prop) is set into the slope: its
			# lowest point on the lowest ground under it, so it is buried uphill and never hangs
			# over the ground downhill. The limits above keep that burial shallow.
			var local_up := basis.transposed() * it.dir
			var radial_low := model.get_support(-local_up).dot(local_up)
			it.trim_height = lo - radial_low
		if sunk:
			it.trim_height = 0.0
		var xf := Transform3D(basis, base + it.dir * (it.trim_height + it.lift_m * it.scale))
		var bounds := xf * model
		if it.row:
			# A world box round a turned house on a sphere is far wider than the house; its row's spacing
			# keeps it off its neighbours, so it claims only its middle and still yields to everything else.
			bounds = AABB(bounds.get_center() - bounds.size * ROW_CLAIM * 0.5, bounds.size * ROW_CLAIM)
		# The dresser found each civic piece clear ground of its own (TownDresser._free), which a world
		# box round a turned neighbour would deny it.
		if not civic and _solids.overlaps(bounds, own_near):
			_refuse(it, "taken")
			continue
		if sunk and it.key.get_slice("/", 1) in ["drain", "barrier", "sick_mark"]:
			kept.append(entry)   # and claims nothing: the houses beside it keep their ground
			continue
		_solids.add(slot, bounds)
		if not it.key.begins_with("tree_") and it.key != "commons/garden" and it.key != "town_props/fence":
			_structure_solids.add(slot, bounds)
		kept.append(entry)
	return kept


static func _refuse(it: Item, why: String) -> void:
	if log_placements:
		_log_lock.lock()
		refused_log.append([it.key, why, it.dir])
		_log_lock.unlock()


# Where a building's base meets the ground: the footprint (x and z) of its vertices within half a
# metre of its lowest, and that lowest y. Low-poly walls often have vertices only at their outer
# corners, so require base vertices across all four quadrants of the footprint (not a single post or
# fence line) rather than expecting vertices inside 70% of a 4 x 4 grid.
static func _footing(mesh: Mesh) -> Array:
	if mesh == null:
		return []
	var low := INF
	var verts := PackedVector3Array()
	for surf in mesh.get_surface_count():
		var v: PackedVector3Array = mesh.surface_get_arrays(surf)[Mesh.ARRAY_VERTEX]
		verts.append_array(v)
	for v in verts:
		low = minf(low, v.y)
	var base := PackedVector3Array()
	var lo2 := Vector2(INF, INF)
	var hi2 := Vector2(-INF, -INF)
	for v in verts:
		if v.y <= low + 0.5:
			base.append(v)
			lo2 = Vector2(minf(lo2.x, v.x), minf(lo2.y, v.z))
			hi2 = Vector2(maxf(hi2.x, v.x), maxf(hi2.y, v.z))
	if base.size() < 4 or hi2.x - lo2.x < 1.0 or hi2.y - lo2.y < 1.0:
		return []
	var mid := (lo2 + hi2) * 0.5
	var quads := 0
	for v in base:
		var q := (1 if v.x >= mid.x else 0) | (2 if v.z >= mid.y else 0)
		quads |= 1 << q
	if quads != 15:
		return []
	return [Rect2(lo2, hi2 - lo2), low]


# The plinth: a unit block (x and z -0.5..0.5, y 0 down to -1) of packed earth in the local soil's colour
# (palette slot SOIL), its sides splayed a little toward the ground so it reads as a terrace.
static func _plinth_mesh() -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var flare := 0.04
	var top := [Vector3(-0.5, 0, -0.5), Vector3(0.5, 0, -0.5), Vector3(0.5, 0, 0.5), Vector3(-0.5, 0, 0.5)]
	var bottom := [Vector3(-0.5 - flare, -1, -0.5 - flare), Vector3(0.5 + flare, -1, -0.5 - flare),
		Vector3(0.5 + flare, -1, 0.5 + flare), Vector3(-0.5 - flare, -1, 0.5 + flare)]
	var slot := float(SceneryPalette.SOIL) / 15.0
	var quads := [[top[0], top[3], top[2], top[1], 1.0]]
	for k in 4:
		quads.append([top[k], top[(k + 1) % 4], bottom[(k + 1) % 4], bottom[k], 0.82])
	for q in quads:
		var n: Vector3 = ((q[1] as Vector3) - (q[0] as Vector3)).cross((q[2] as Vector3) - (q[0] as Vector3)).normalized()
		st.set_color(Color(slot, q[4], 0.0, 1.0))
		st.set_normal(n)
		for idx in [0, 2, 1, 0, 3, 2]:  # clockwise seen from outside: Godot's front faces
			st.add_vertex(q[idx])
	return st.commit()


static func _placement_priority(key: String) -> int:
	var family := SceneryAssets.whole(key).get_slice("/", 0)
	# A new residential block must never displace a civic landmark.
	if family in ["hall", "seats"] or key == "commons/hall":
		return -1
	if family.begins_with("tree_"):
		return 4
	if key == "commons/garden":
		return 3
	if family in ["quarters", "commons", "hut", "warehouse", "granary", "dock", "town_house", "homestead", "workshop", "early", "defences"]:
		return 0
	return 1


func _place(items: Array) -> void:
	for entry in items:
		var it: Item = entry[1]
		_append(entry[0], it, it.anchor)


func _item_basis(it: Item) -> Basis:
	var up := it.dir.normalized()
	var fwd := Vector3.ZERO
	if it.face != Vector3.ZERO:
		# Toward the place it faces, along the ground.
		var toward := it.face.normalized() - it.dir.normalized()
		fwd = (toward - up * toward.dot(up))
		fwd = fwd.normalized() if fwd.length_squared() > 1e-14 else Vector3.ZERO
	if fwd == Vector3.ZERO:
		var ref := Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT
		var e := ref.cross(up).normalized()
		var n := up.cross(e)
		fwd = e * cos(it.yaw) + n * sin(it.yaw)
	var right := up.cross(fwd).normalized()
	var u := up
	if it.tilt != 0.0:
		u = u.rotated(fwd, it.tilt)
		right = right.rotated(fwd, it.tilt)
	var s := it.scale
	return Basis(right * s, u * s, fwd * s)


func _append(chunk: Dictionary, it: Item, at: Vector3) -> void:
	var basis := _item_basis(it)
	var lift := it.lift_m * it.scale + it.trim_height
	var centre: Vector3 = chunk["centre"]
	# Stored about the chunk's centre. From the ground's radius, in doubles (GDScript's float) to the
	# one rounding at the end: in planet space float32 is good to 0.4 m, about the centre to a millimetre.
	var o: Vector3
	if it.ground_r > 0.0 and at == it.anchor:
		var dx := float(it.dir.x)
		var dy := float(it.dir.y)
		var dz := float(it.dir.z)
		var r := (it.ground_r + lift) / sqrt(dx * dx + dy * dy + dz * dz)
		o = Vector3(dx * r - float(centre.x), dy * r - float(centre.y), dz * r - float(centre.z))
	else:
		o = at + at.normalized() * lift - centre
	if log_placements:
		var known: Array = _ctx.known
		var r: PackedFloat64Array = _ctx.sim.placement_rounding(known[0], known[1], PackedVector3Array([it.dir]),
			PackedFloat64Array([lift]), PackedVector3Array([o]), PackedVector3Array([centre]), _ctx.exag)
		if r.size() == 2:
			_log_lock.lock()
			placement_log.append([it.key, r[0], r[1], it.dir, lift, o, centre])
			_log_lock.unlock()
	var store: Dictionary = chunk["items"]
	var model: AABB = _model_bounds.get(it.key, AABB())
	var bounds := Transform3D(basis, o + centre) * model
	chunk["bounds"] = (chunk["bounds"] as AABB).merge(bounds)
	var key := NEAR_MARK + it.key if it.near else it.key
	if not store.has(key):
		store[key] = PackedFloat32Array()
	var a: PackedFloat32Array = store[key]
	a.append_array([basis.x.x, basis.y.x, basis.z.x, o.x,
		basis.x.y, basis.y.y, basis.z.y, o.y,
		basis.x.z, basis.y.z, basis.z.z, o.z,
		float(it.cell), float(it.biome), it.seed, it.flags])
	store[key] = a
	if it.plinth > 0.0 and _feet.has(it.key):
		# The unit plinth (_plinth_mesh) under the base's footprint, from the base down by it.plinth.
		var feet: Array = _feet[it.key]
		var r: Rect2 = feet[0]
		var under := Transform3D(Basis.from_scale(Vector3(r.size.x, it.plinth / it.scale, r.size.y)),
			Vector3(r.get_center().x, float(feet[1]), r.get_center().y))
		var pxf := Transform3D(basis, o) * under
		var pbox := pxf * AABB(Vector3(-0.6, -1.0, -0.6), Vector3(1.2, 1.0, 1.2))
		pbox.position += centre
		chunk["bounds"] = (chunk["bounds"] as AABB).merge(pbox)
		var plinth_key := NEAR_MARK + PLINTH_KEY if it.near else PLINTH_KEY
		if not store.has(plinth_key):
			store[plinth_key] = PackedFloat32Array()
		var pa: PackedFloat32Array = store[plinth_key]
		var pb := pxf.basis
		pa.append_array([pb.x.x, pb.y.x, pb.z.x, pxf.origin.x,
			pb.x.y, pb.y.y, pb.z.y, pxf.origin.y,
			pb.x.z, pb.y.z, pb.z.z, pxf.origin.z,
			float(it.cell), float(it.biome), it.seed, 0.0])
		store[plinth_key] = pa


# Lays the roads of the open land routes, each way once however many routes
# share it. The trade worker supplies the same sampled curves used for
# wagons and map ribbons. A job's data:
# [slot, sig, "roads", null, distance, edges, next edge, chunks, buckets].
func _roads_part(job: Array, t0: int, budget: int) -> bool:
	if job.size() < 9:
		_road_solids = AssetClearance.new(6.0 / _planet_km)
		job.append_array([_ctx.sim.get_trade_road_edges(), 0, [], {}])
	var all: Array = job[5]
	var n_edges := all.size()
	var buckets: Dictionary = job[8]
	var unit := SceneryAssets.KM_PER_M / _planet_km
	var i: int = job[6]
	while i < n_edges:
		if i % 64 == 0 and _interrupted():
			return false
		if Time.get_ticks_usec() - t0 >= budget:
			job[6] = i
			return false
		var e: Array = all[i]
		if (_ctx.focus as Vector3).distance_to(e[1]) * _planet_km > ROAD_DETAIL_KM:
			i += 1
			continue
		var ek: int = e[0]
		var pts: PackedVector3Array = e[4]
		# The road cache can predate the detailed terrain. Keep the
		# route's bearings and refit its height with the houses.
		var known: Array = _ctx.known
		pts = _meet_streets(pts)
		pts = _ctx.sim.surface_points(known[0], known[1], pts, _ctx.exag, true)
		pts = _follow_ground(pts, known)
		if pts.size() >= 2:
			var mid := pts[pts.size() / 2]
			var q := mid * (_planet_km / ROAD_CHUNK_KM)
			var bk := "%d_%d_%d" % [int(floor(q.x)), int(floor(q.y)), int(floor(q.z))]
			if not buckets.has(bk):
				buckets[bk] = [Vector3.ZERO, [], AABB(mid, Vector3.ZERO), false]
			var bucket: Array = buckets[bk]
			bucket[0] = (bucket[0] as Vector3) + mid
			var bounds: AABB = bucket[2]
			for pt in pts:
				bounds = bounds.expand(pt)
			bucket[2] = bounds
			var paved := bool(e[3])
			var half_m := 2.4 if paved else 2.0
			var runs: Array = bucket[1]
			var cur := PackedVector3Array()
			for s in pts.size() - 1:
				_collect_road_runs(runs, cur, pts[s], pts[s + 1], half_m, unit)
			if cur.size() >= 2:
				runs.append(cur)
			bucket[3] = bool(bucket[3]) or paved
		i += 1
	job[6] = i
	_far_roads_dirty = true
	_solid_dirty = true
	for bk in buckets:
		if _interrupted():
			return false
		var bucket: Array = buckets[bk]
		var chunk := _chunk((bucket[0] as Vector3).normalized(), {}, true)
		chunk["bounds"] = (bucket[2] as AABB).grow(2.0 / _planet_km)
		var paved := bool(bucket[3])
		var half_m := 2.4 if paved else 2.0
		for run: PackedVector3Array in bucket[1]:
			_append_road_ribbon(chunk, run, half_m, paved, 0.92, true, true)
		(job[7] as Array).append(chunk)
	return true


# A road between two places runs from the last corner of the streets of the one to that of the other: its
# own first points, laid to the middle of a place before it had streets, are left out inside them.
func _meet_streets(pts: PackedVector3Array) -> PackedVector3Array:
	if pts.size() < 2:
		return pts
	var ends := [Vector3.ZERO, Vector3.ZERO]
	var reach := [0.0, 0.0]
	for e in 2:
		var at := (pts[0] if e == 0 else pts[pts.size() - 1]).normalized()
		var town: Array = []
		for id in _town_ways:
			if at.distance_to(_town_ways[id][0]) * _planet_km < 1.5:
				town = _town_ways[id]
				break
		if town.is_empty():
			continue
		var site: Vector3 = town[0]
		var toward := Vector3.ZERO
		for i in pts.size():
			toward = pts[i if e == 0 else pts.size() - 1 - i].normalized() - site
			if toward.length() * _planet_km > 2.0:
				break
		toward = (toward - site * toward.dot(site)).normalized()
		var best := -INF
		for corner: Vector3 in town[1]:
			var d := corner - site
			var along := d.dot(toward)
			var score := along - 0.6 * (d - toward * along).length()
			if score > best:
				best = score
				ends[e] = corner
				reach[e] = d.length() + 0.06 / _planet_km
	var out := PackedVector3Array()
	if ends[0] != Vector3.ZERO:
		out.append(ends[0])
	for p in pts:
		var d := p.normalized()
		if (ends[0] == Vector3.ZERO or d.distance_to(pts[0].normalized()) > reach[0]) \
				and (ends[1] == Vector3.ZERO or d.distance_to(pts[pts.size() - 1].normalized()) > reach[1]):
			out.append(p)
	if ends[1] != Vector3.ZERO:
		out.append(ends[1])
	return out


const ROAD_FIT_M := 0.25            # a road piece may stand this far (m) off the drawn ground along its length
const ROAD_FIT_MIN_M := 10.0        # and is not cut shorter than this

# A road piece is straight between its two ends, both on the ground; the sampled route can be
# kilometres between points and the drawn ground (exaggerated, and bent along each terrain tile's
# triangles) leaves a straight piece buried in a rise or floating over a dip. Each piece whose
# quarter points are off the ground by more than ROAD_FIT_M is cut at the worst of them, down to
# ROAD_FIT_MIN_M, so every piece follows the ground it is drawn on.
func _follow_ground(pts: PackedVector3Array, known: Array) -> PackedVector3Array:
	if pts.size() < 2:
		return pts
	var m_per := _planet_km * 1000.0
	var min_len := ROAD_FIT_MIN_M / m_per
	var cur := pts
	for _depth in 9:
		var probes := PackedVector3Array()
		for i in cur.size() - 1:
			for t in [0.25, 0.5, 0.75]:
				probes.append((cur[i].lerp(cur[i + 1], t)).normalized())
		var ground: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], probes, _ctx.exag, true)
		if ground.size() != probes.size():
			return cur
		var next := PackedVector3Array()
		var split := false
		for i in cur.size() - 1:
			next.append(cur[i])
			if cur[i].distance_to(cur[i + 1]) <= 2.0 * min_len:
				continue
			var worst := 0.0
			var at := -1
			for k in 3:
				var chord: Vector3 = cur[i].lerp(cur[i + 1], [0.25, 0.5, 0.75][k])
				var dev := absf(ground[i * 3 + k].length() - chord.length()) * m_per
				if dev > worst:
					worst = dev
					at = k
			if worst > ROAD_FIT_M:
				next.append(ground[i * 3 + at])
				split = true
		next.append(cur[cur.size() - 1])
		cur = next
		if not split:
			break
	return cur


# Collects continuous unobstructed spans of a trade road into `runs`, breaking at rivers
# and buildings (subdividing near buildings so the road reaches right up to the perimeter).
func _collect_road_runs(runs: Array, cur: PackedVector3Array, a: Vector3, b: Vector3, half_m: float, unit: float, depth := 0) -> void:
	var half_dir := half_m / (_planet_km * 1000.0)
	if _road_over_river(_ctx.sim, a, b, half_dir):
		if depth < 7 and a.distance_to(b) > 14.0 * unit:
			var halfway := a.lerp(b, 0.5).normalized()
			_collect_road_runs(runs, cur, a, halfway, half_m, unit, depth + 1)
			_collect_road_runs(runs, cur, halfway, b, half_m, unit, depth + 1)
			return
		if cur.size() >= 2:
			runs.append(cur.duplicate())
		cur.clear()
		return
	var mid := (a + b) * 0.5
	var up := mid.normalized()
	var along := b - a
	if along.length_squared() < 1e-16:
		return
	var side := up.cross(along.normalized()).normalized() * half_dir
	var box := AABB(a - side, Vector3.ZERO).expand(a + side).expand(b - side).expand(b + side)
	if _road_blocked(_structure_solids, box, up):
		if depth < 7 and a.distance_to(b) > 20.0 * unit:
			_collect_road_runs(runs, cur, a, mid, half_m, unit, depth + 1)
			_collect_road_runs(runs, cur, mid, b, half_m, unit, depth + 1)
		else:
			if cur.size() >= 2:
				runs.append(cur.duplicate())
			cur.clear()
		return
	if cur.is_empty():
		cur.append(a)
	cur.append(b)
	_road_solids.add("roads", box.merge(AABB(box.position + up * (0.22 * unit), box.size)))


# Builds a continuous, terrain-conforming mitered ribbon mesh for a polyline of ground directions
# into `chunk["road_geo"]`, with 3 cross-section vertices (left, crown, right) per station.
func _append_road_ribbon(chunk: Dictionary, pts_in: PackedVector3Array, half_m: float, paved: bool,
		opacity: float, cap_start: bool, cap_end: bool, kind := -1.0) -> void:
	if pts_in.size() < 2:
		return
	var m_per := _planet_km * 1000.0
	var unit := SceneryAssets.KM_PER_M / _planet_km
	var half_dir := half_m / m_per
	var dirs := PackedVector3Array()
	for p in pts_in:
		var n := p.normalized()
		if dirs.is_empty() or dirs[dirs.size() - 1].distance_to(n) * m_per > 0.25:
			dirs.append(n)
	if dirs.size() < 2:
		return
	# Insert 1.6 m taper stations at capped ends so open endpoints feather out smoothly.
	var taper := 1.6 / m_per
	if cap_start:
		var d0 := dirs[0].distance_to(dirs[1])
		if d0 > taper * 1.5:
			dirs.insert(1, dirs[0].lerp(dirs[1], taper / d0).normalized())
	if cap_end:
		var last := dirs.size() - 1
		var d1 := dirs[last - 1].distance_to(dirs[last])
		if d1 > taper * 1.5:
			dirs.insert(last, dirs[last].lerp(dirs[last - 1], taper / d1).normalized())
	var m := dirs.size()
	var sample_dirs := PackedVector3Array()
	sample_dirs.resize(m * 3)
	var dists := PackedFloat32Array()
	dists.resize(m)
	var cum := 0.0
	for k in m:
		if k > 0:
			cum += dirs[k - 1].distance_to(dirs[k]) * m_per
		dists[k] = cum
		var up := dirs[k]
		var fwd := Vector3.ZERO
		if k > 0:
			var t0 := dirs[k] - dirs[k - 1]
			t0 -= up * t0.dot(up)
			if t0.length_squared() > 1e-16:
				fwd += t0.normalized()
		if k + 1 < m:
			var t1 := dirs[k + 1] - dirs[k]
			t1 -= up * t1.dot(up)
			if t1.length_squared() > 1e-16:
				fwd += t1.normalized()
		if fwd.length_squared() < 1e-16:
			fwd = (dirs[1] - dirs[0]) if m > 1 else Vector3.FORWARD
		fwd = (fwd - up * fwd.dot(up)).normalized()
		var side := up.cross(fwd).normalized() * half_dir
		sample_dirs[k * 3] = (up - side).normalized()
		sample_dirs[k * 3 + 1] = up
		sample_dirs[k * 3 + 2] = (up + side).normalized()
	var known: Array = _ctx.known
	var samples: Array = _ctx.sim.land_samples(known[0], known[1], sample_dirs, _ctx.exag)
	var radii: PackedFloat64Array = samples[2]
	if radii.size() != sample_dirs.size():
		return
	var geo: Array = chunk["road_geo"]
	var verts: PackedVector3Array = geo[0]
	var norms: PackedVector3Array = geo[1]
	var uvs: PackedVector2Array = geo[2]
	var cols: PackedColorArray = geo[3]
	var bounds: AABB = chunk["bounds"]
	var centre: Vector3 = chunk["centre"]
	var cx := float(centre.x)
	var cy := float(centre.y)
	var cz := float(centre.z)
	var edge_lift := (0.08 if paved else 0.065) * unit
	var crown_lift := (0.14 if paved else 0.115) * unit
	var pval := kind if kind >= 0.0 else (1.0 if paved else 0.0)
	var base := verts.size()
	var add_count := (m - 1) * 12
	verts.resize(base + add_count)
	norms.resize(base + add_count)
	uvs.resize(base + add_count)
	cols.resize(base + add_count)
	var local_pts := PackedVector3Array()
	local_pts.resize(m * 3)
	for k in m:
		for s_i in 3:
			var si := k * 3 + s_i
			var sd := sample_dirs[si]
			var lift := crown_lift if s_i == 1 else edge_lift
			var r := radii[si] + lift
			var lp := Vector3(float(sd.x) * r - cx, float(sd.y) * r - cy, float(sd.z) * r - cz)
			local_pts[si] = lp
			if s_i != 1:
				bounds = bounds.expand(lp + centre)
	var idx := base
	for k in m - 1:
		var u0 := dirs[k]
		var u1 := dirs[k + 1]
		var l0 := local_pts[k * 3]
		var c0 := local_pts[k * 3 + 1]
		var r0 := local_pts[k * 3 + 2]
		var l1 := local_pts[(k + 1) * 3]
		var c1 := local_pts[(k + 1) * 3 + 1]
		var r1 := local_pts[(k + 1) * 3 + 2]
		var f0 := 0.0 if (cap_start and k == 0) else 1.0
		var f1 := 0.0 if (cap_end and k + 1 == m - 1) else 1.0
		if kind >= 0.0:   # a patch of ground: how far along it lies, for its rounded edge
			f0 = float(k) / float(m - 1)
			f1 = float(k + 1) / float(m - 1)
		var col0 := Color(pval, f0, half_m / 32.0, opacity)
		var col1 := Color(pval, f1, half_m / 32.0, opacity)
		var v0 := dists[k]
		var v1 := dists[k + 1]
		# Left half (UV.x: -1 -> 0)
		verts[idx] = l0; norms[idx] = u0; uvs[idx] = Vector2(-1.0, v0); cols[idx] = col0; idx += 1
		verts[idx] = c0; norms[idx] = u0; uvs[idx] = Vector2(0.0, v0); cols[idx] = col0; idx += 1
		verts[idx] = c1; norms[idx] = u1; uvs[idx] = Vector2(0.0, v1); cols[idx] = col1; idx += 1
		verts[idx] = l0; norms[idx] = u0; uvs[idx] = Vector2(-1.0, v0); cols[idx] = col0; idx += 1
		verts[idx] = c1; norms[idx] = u1; uvs[idx] = Vector2(0.0, v1); cols[idx] = col1; idx += 1
		verts[idx] = l1; norms[idx] = u1; uvs[idx] = Vector2(-1.0, v1); cols[idx] = col1; idx += 1
		# Right half (UV.x: 0 -> +1)
		verts[idx] = c0; norms[idx] = u0; uvs[idx] = Vector2(0.0, v0); cols[idx] = col0; idx += 1
		verts[idx] = r0; norms[idx] = u0; uvs[idx] = Vector2(1.0, v0); cols[idx] = col0; idx += 1
		verts[idx] = r1; norms[idx] = u1; uvs[idx] = Vector2(1.0, v1); cols[idx] = col1; idx += 1
		verts[idx] = c0; norms[idx] = u0; uvs[idx] = Vector2(0.0, v0); cols[idx] = col0; idx += 1
		verts[idx] = r1; norms[idx] = u1; uvs[idx] = Vector2(1.0, v1); cols[idx] = col1; idx += 1
		verts[idx] = c1; norms[idx] = u1; uvs[idx] = Vector2(0.0, v1); cols[idx] = col1; idx += 1
	chunk["bounds"] = bounds


# A house at the end of a kilometre-long span should interrupt only
# the last few metres. Split obstructed spans down to short approaches.
func _road_span(pieces: Array, a: Vector3, b: Vector3, model: AABB, unit: float, seed: float, depth := 0) -> void:
	var width := maxf(-model.position.x, model.end.x) * unit
	if _road_over_river(_ctx.sim, a, b, width):
		return
	var piece := _stretch_segment(a, b, unit, 10.0, 0.24, 8, seed, 0.0)
	if piece.is_empty():
		return
	var box := AssetClearance.transform_at(piece, 0) * model
	var up := (a + b).normalized()
	if _road_blocked(_structure_solids, box, up):
		if depth < 7 and a.distance_to(b) > 24.0 * unit:
			var mid := (a + b) * 0.5
			_road_span(pieces, a, mid, model, unit, seed, depth + 1)
			_road_span(pieces, mid, b, model, unit, seed, depth + 1)
		return
	pieces.append(piece)
	_road_solids.add("roads", box.merge(AABB(box.position + up * (0.22 * unit), box.size)))


# Test above the road as well, including houses seated above sloping ground.
func _road_blocked(solids: AssetClearance, box: AABB, up: Vector3) -> bool:
	var raised := AABB(box.position + up * (0.00075 / _planet_km), box.size)
	return solids != null and solids.overlaps(box.merge(raised))


# The stretch of the road `a`..`b` that crosses a river: its two ends (directions), a little clear of
# the water, found by walking `parts` short pieces. Empty when no piece meets the water.
func _river_span(a: Vector3, b: Vector3, parts: int) -> PackedVector3Array:
	var first := -1
	var last := -1
	for k in parts:
		var p0 := a.slerp(b, float(k) / parts)
		var p1 := a.slerp(b, float(k + 1) / parts)
		if _road_over_river(_ctx.sim, p0, p1, 0.0023 / _planet_km):
			if first < 0:
				first = k
			last = k
	if first < 0:
		return PackedVector3Array()
	return PackedVector3Array([a.slerp(b, float(maxi(first - 1, 0)) / parts), a.slerp(b, float(mini(last + 2, parts)) / parts)])


# A road ribbon can hit a river even when its centre line stays on the bank.
static func _road_over_river(sim: SimCore, a: Vector3, b: Vector3, half_width: float, clearance_km := 0.02) -> bool:
	if sim == null or a.distance_squared_to(b) < 1e-16:
		return false
	var an := a.normalized()
	var bn := b.normalized()
	var cross_v := (an + bn).cross(bn - an)
	if cross_v.length_squared() < 1e-16:
		return false
	var side := cross_v.normalized() * half_width
	var corners := PackedVector3Array([
		(an - side).normalized(), (an + side).normalized(),
		(bn + side).normalized(), (bn - side).normalized()])
	return sim.river_covers_footprint(corners, clearance_km)


# One elongated model (road, boardwalk, bridge) spanning `a..b`, stretched along its forward axis.
static func _stretch_segment(a: Vector3, b: Vector3, s: float, model_len_m: float, lift_m: float,
		biome: int, seed: float, flags: float) -> PackedFloat32Array:
	var mid := (a + b) * 0.5
	var up := mid.normalized()
	var along := b - a
	var len_units := along.length()
	if len_units <= 0.0:
		return PackedFloat32Array()
	var fwd := along / len_units
	var right := up.cross(fwd).normalized()
	if right.is_zero_approx():
		return PackedFloat32Array()
	up = fwd.cross(right)
	var stretch := len_units / (model_len_m * s)
	var o := mid + up * (lift_m * s)
	return PackedFloat32Array([right.x * s, up.x * s, fwd.x * s * stretch, o.x,
		right.y * s, up.y * s, fwd.y * s * stretch, o.y,
		right.z * s, up.z * s, fwd.z * s * stretch, o.z,
		-1.0, float(biome), seed, flags])


# --- Bands (as the camera moves) ------------------------------------------------------

func _process(_delta: float) -> void:
	if not active() or not main.state.get("locked", false):
		return
	var now_ms := Time.get_ticks_msec()
	var paused: bool = main.state.get("paused", false)
	if not _due.is_empty():
		main.sim.sync_village_food_texture(_food_tex)
		if _task < 0:
			_planet_km = _due.params.radius_km
		_set_ranges()
		_layout_due = _due
		_due = {}
	for l6 in main.region_view.pop_upgraded_l6():
		_upgraded_l6_set[l6] = true
	var focus: Vector3 = main.rig.eye().normalized()
	var moved := _focus == Vector3.ZERO or focus.distance_to(_focus) * _planet_km > RECENTER_KM
	# Finish a batch before committing another diff. Coalesce intervening snapshots,
	# including the last one before a pause. Camera movement also wakes the layout.
	var sync_interval_ms: float = (8000.0 if (not paused and main.speed_years_per_second() >= 2.5) else SYNC_S * 1000.0)
	if _task >= 0 or not _jobs.is_empty() or _chunks_dirty:
		_work()
	elif moved or _near_due() or (not _layout_due.is_empty() and (paused or now_ms - _ms >= sync_interval_ms)):
		var start := Time.get_ticks_usec()
		_layout_due = {}
		_layout(main.state, focus, moved)
		main._prof("places_layout", start)
	# A committed tile is ready for placement even while distant terrain
	# streams. During a turn the global work queue may never empty.
	elif not _upgraded_l6_set.is_empty() and not _chunks.is_empty() and (paused or now_ms - _ms >= 4000):
		var hit_chunk := false
		for ch in _chunks:
			var fc := Globe._cube_face_uv(ch["centre"])
			var tx6 := clampi(int(floor((float(fc[1]) + 1.0) * 32.0)), 0, 63)
			var ty6 := clampi(int(floor((float(fc[2]) + 1.0) * 32.0)), 0, 63)
			if _upgraded_l6_set.has(Vector3i(int(fc[0]), tx6, ty6)):
				hit_chunk = true
				break
		_upgraded_l6_set.clear()
		if hit_chunk:
			_layout(main.state, focus, true)
	var origin: Vector3 = main.rig.world_origin
	if (origin != _draw_at) and (origin == Vector3.ZERO or origin.distance_to(_draw_at) > SceneryView.REANCHOR):
		var big_jump := _draw_at == Vector3.ZERO or origin == Vector3.ZERO or origin.distance_to(_draw_at) > 0.05
		_draw_at = origin
		_mk_sig.clear()
		_near_roads_sig = ""
		_near_road_sigs.fill("")
		_pending_near_road_buckets.clear()
		main.sim.reset_place_band_sigs(false)
		if not _chunks.is_empty():
			# world_root.position = -u_world_origin keeps existing nodes exact at their previous anchor
			# while sliced _upload() re-anchors them smoothly; flush synchronously only while paused.
			_assign_bands(true, big_jump and paused)
			if big_jump and paused:
				_flush_uploads()
	if not _chunks.is_empty():
		var t0 := Time.get_ticks_usec()
		var now := Time.get_ticks_msec()
		if now - _scan_ms >= 150:
			_scan_ms = now
			_assign_bands(false)
		main._prof("places", t0)
	if not _pending.is_empty() or not _pending_far_road_buckets.is_empty() or not _pending_near_road_buckets.is_empty():
		_upload()


func apply_quality() -> void:
	_set_ranges()
	if not _chunks.is_empty():
		_assign_bands(true)


func set_lighting(sun: Vector3, day_night: float, night_lvl := 0.03) -> void:
	for mat in [_far_road_mat, _near_road_mat]:
		if mat != null:
			(mat as ShaderMaterial).set_shader_parameter("sun_dir", sun)
			(mat as ShaderMaterial).set_shader_parameter("day_night", day_night)
			(mat as ShaderMaterial).set_shader_parameter("night_level", night_lvl)


func _rebuild_near_road_bucket(bi: int, indices: PackedInt32Array, sig: String) -> void:
	if bi < 0 or bi >= _near_road_buckets.size():
		return
	var node: MeshInstance3D = _near_road_buckets[bi]
	if sig == _near_road_sigs[bi]:
		return
	_near_road_sigs[bi] = sig
	var nr := indices.size()
	if nr == 0:
		node.mesh = null
		node.visible = false
		return
	var geos: Array = []
	var offsets := PackedVector3Array()
	geos.resize(nr)
	offsets.resize(nr)
	var valid := 0
	var nc := _chunks.size()
	var box := AABB()
	var has_box := false
	for i in nr:
		var ci := indices[i]
		if ci < 0 or ci >= nc:
			continue
		var ch: Dictionary = _chunks[ci]
		geos[valid] = ch["road_geo"]
		offsets[valid] = (ch["centre"] as Vector3) - _draw_at
		var cb: AABB = ch["bounds"]
		if has_box:
			box = box.merge(cb)
		else:
			box = cb
			has_box = true
		valid += 1
	if valid == 0:
		node.mesh = null
		node.visible = false
		return
	if valid < nr:
		geos.resize(valid)
		offsets.resize(valid)
	var arrays: Array = SimCore.merge_road_meshes(geos, offsets)
	if arrays.is_empty():
		node.mesh = null
		node.visible = false
		return
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	node.position = _draw_at
	node.mesh = mesh
	if has_box:
		box.position -= _draw_at
		node.custom_aabb = box.grow(0.005)
	node.visible = true


func _queue_near_roads(road_indices: PackedInt32Array, immediate: bool) -> void:
	if _near_roads == null:
		return
	var buckets: Array = []
	buckets.resize(NEAR_ROAD_BUCKETS)
	for bi in NEAR_ROAD_BUCKETS:
		buckets[bi] = []
	var nc := _chunks.size()
	for i in road_indices.size():
		var ci := road_indices[i]
		if ci < 0 or ci >= nc:
			continue
		var c: Vector3 = _chunks[ci]["centre"]
		var bi := (int(floor((c.x + 2.0) * 64.0)) & 3) | ((int(floor((c.y + 2.0) * 64.0)) & 3) << 2)
		(buckets[bi] as Array).append(ci)
	_pending_near_road_buckets.clear()
	for bi in NEAR_ROAD_BUCKETS:
		var list: Array = buckets[bi]
		var nr := list.size()
		var h: int = 0
		for j in nr:
			var cid: int = int(_chunks[int(list[j])]["id"])
			h = cid * 1000003 if j == 0 else h * 31 + cid
		var sig := "%d:%d:%.4f,%.4f,%.4f" % [h, nr, _draw_at.x, _draw_at.y, _draw_at.z]
		if sig == _near_road_sigs[bi]:
			continue
		var arr := PackedInt32Array(list)
		if immediate:
			_rebuild_near_road_bucket(bi, arr, sig)
		else:
			_pending_near_road_buckets.append([bi, arr, sig])


func has_far_roads() -> bool:
	for fnode in _far_road_buckets:
		if fnode.visible and fnode.mesh != null:
			return true
	return false


func _rebuild_far_road_bucket(bi: int, arrays: Array, sig: String, box: AABB) -> void:
	if bi < 0 or bi >= _far_road_buckets.size():
		return
	if sig == _far_road_sigs[bi]:
		return
	_far_road_sigs[bi] = sig
	var node: MeshInstance3D = _far_road_buckets[bi]
	if arrays.is_empty():
		node.mesh = null
		node.visible = false
		return
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	node.mesh = mesh
	node.custom_aabb = box
	node.visible = true


func _queue_far_roads(buckets: Array, immediate: bool) -> void:
	_pending_far_road_buckets.clear()
	var n := mini(buckets.size(), _far_road_buckets.size())
	for bi in n:
		var entry: Dictionary = buckets[bi]
		var sig := String(entry.get("sig", "0"))
		if sig == _far_road_sigs[bi]:
			continue
		var arrays: Array = entry.get("arrays", [])
		var box: AABB = entry.get("aabb", AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6)))
		if immediate:
			_rebuild_far_road_bucket(bi, arrays, sig, box)
		else:
			_pending_far_road_buckets.append([bi, arrays, sig, box])


# Keep layout and bounds in memory. Frustum culling, tier hysteresis, bucket grouping,
# and dirty-key signature detection all run in C++ (SimCore.assign_place_bands).
func _assign_bands(force: bool, initial := false) -> void:
	var cam: Camera3D = main.rig.camera
	if cam == null:
		return
	var cp: Vector3 = main.rig.eye()
	var fwd := cam.global_basis.z
	var rs := GraphicsQuality.range_scale()
	var move_thr := clampf(main.rig.dist * _planet_km * 0.12, 1.0, 24.0) * rs
	if not _near_slots.is_empty():
		move_thr = clampf((cp.length() - 1.0) * _planet_km * 0.3, NEAR_SCAN_KM * 0.5, NEAR_SCAN_KM * 4.0) * rs
	if not force and _scan_eye != Vector3.ZERO \
			and cp.distance_to(_scan_eye) * _planet_km < move_thr \
			and fwd.dot(_scan_forward) > 0.985:
		return
	var planes: Array[Plane] = main.rig.frustum()
	_scan_eye = cp
	_scan_forward = fwd
	_scan_planes = planes
	var near_road_lim := ROAD_HANDOFF_MAX_KM * rs + 45.0
	var tier_keys := TIERS.keys()
	var tier_vals := TIERS.values()
	var n_tiers := tier_vals.size()
	var limits := PackedFloat32Array()
	var lod0_in_lim := PackedFloat32Array()
	var lod0_out_lim := PackedFloat32Array()
	var lod1_min_lim := PackedFloat32Array()
	limits.resize(n_tiers)
	lod0_in_lim.resize(n_tiers)
	lod0_out_lim.resize(n_tiers)
	lod1_min_lim.resize(n_tiers)
	var outer_pad := maxf(move_thr * 1.25, 4.0)
	for ti in n_tiers:
		var tname := String(tier_keys[ti])
		var spec: Array = tier_vals[ti]
		var d0 := float(spec[0]) * rs
		var d1 := float(spec[1]) * rs
		var b0 := float(spec[2]) * rs
		var b1 := float(spec[3]) * rs
		var split_pad := clampf(move_thr * 1.25, 0.2, minf(d0 * 0.45, 8.0))
		limits[ti] = d1 + b1 + outer_pad
		lod0_in_lim[ti] = (d0 + b0) * NEAR_IN + split_pad
		lod0_out_lim[ti] = (d0 + b0) * NEAR_OUT + split_pad * 1.4
		lod1_min_lim[ti] = maxf(0.0, d0 - b0 - split_pad * 1.4)
		if tname == "road":
			limits[ti] = maxf(limits[ti], near_road_lim)
		elif tname.begins_with("near"):
			var pad := move_thr * 1.1   # as far as the camera goes before the chunks are looked at again
			limits[ti] = d1 + b1 + 5.0 * NEAR_SCAN_KM * rs
			lod0_in_lim[ti] = d0 + b0 + pad
			lod0_out_lim[ti] = d0 + b0 + 1.4 * pad
			lod1_min_lim[ti] = maxf(0.0, d0 - b0 - 1.4 * pad)
	var res: Dictionary = main.sim.assign_place_bands(planes, cp, CameraCull.TURN_MARGIN, _planet_km,
		limits, lod0_in_lim, lod0_out_lim, lod1_min_lim, near_road_lim, force, initial)
	_min_town_d = float(res.get("min_town_d", INF))
	_min_road_d = float(res.get("min_road_d", INF))
	_update_tier_visibility(rs)
	var mid_changed: bool = bool(res.get("mid_changed", false))
	var near_changed: bool = bool(res.get("near_changed", false))
	if not mid_changed and not near_changed:
		return
	if initial:
		_initial_upload = true
		_pending.clear()
		_pending_set.clear()
	if mid_changed:
		var mid_ids: PackedInt32Array = res.get("mid_ids", PackedInt32Array())
		_mid.clear()
		for id in mid_ids:
			_mid[id] = true
		var ridx: PackedInt32Array = res.get("road_indices", PackedInt32Array())
		_queue_near_roads(ridx, initial or bool(main.state.get("paused", false)))
		var dmk: PackedInt32Array = res.get("dirty_mid_keys", PackedInt32Array())
		var dmc: Array = res.get("dirty_mid_chunks", [])
		for i in dmk.size():
			var kid: int = dmk[i]
			var k: String = _id_to_key[kid]
			_by_key[k] = dmc[i]
			var mk: String = _id_to_lod1_mk[kid]
			if _mmi.has(mk) and not _pending_set.has(mk):
				_pending_set[mk] = true
				_pending.append(mk)
	if near_changed:
		var near_ids: PackedInt32Array = res.get("near_ids", PackedInt32Array())
		_near.clear()
		for id in near_ids:
			_near[id] = true
		var dnk: PackedInt32Array = res.get("dirty_near_keys", PackedInt32Array())
		var dnc: Array = res.get("dirty_near_chunks", [])
		var near_batch: Array = []
		for i in dnk.size():
			var kid: int = dnk[i]
			var k: String = _id_to_key[kid]
			_near_by_key[k] = dnc[i]
			var mk: String = _id_to_lod0_mk[kid]
			if _mmi.has(mk) and not _pending_set.has(mk):
				_pending_set[mk] = true
				near_batch.append(mk)
		if not near_batch.is_empty():
			# Prioritize close-up LOD0 keys ahead of distant LOD1 updates so buildings and plinths appear together.
			near_batch.append_array(_pending)
			_pending = near_batch


func _tier_max_km(tier: String, rs: float, lod0 := false) -> float:
	var spec: Array = TIERS.get(tier, [])
	if spec.is_empty():
		return 1e9
	if lod0:
		return (float(spec[0]) + float(spec[2])) * rs + 12.0
	return (float(spec[1]) + float(spec[3])) * rs + 24.0


func _tier_visible(mk: String, rs: float) -> bool:
	var lod0 := mk.ends_with("LOD0")
	if not lod0 and not mk.ends_with("LOD1"):
		return true
	var t := _tier_name(mk.substr(0, mk.length() - 5))
	var min_d := _min_road_d if t == "road" else _min_town_d
	return min_d <= _tier_max_km(t, rs, lod0)


func _update_tier_visibility(rs: float) -> void:
	for t in _tier_lod0_nodes:
		var tier := String(t)
		var min_d := _min_road_d if tier == "road" else _min_town_d
		var ok := min_d <= _tier_max_km(tier, rs, true)
		for inst in _tier_lod0_nodes[t]:
			var mmi := inst as MultiMeshInstance3D
			mmi.visible = ok and mmi.multimesh.instance_count > 0
	for t in _tier_lod1_nodes:
		var tier := String(t)
		var min_d := _min_road_d if tier == "road" else _min_town_d
		var ok := min_d <= _tier_max_km(tier, rs, false)
		for inst in _tier_lod1_nodes[t]:
			var mmi := inst as MultiMeshInstance3D
			mmi.visible = ok and mmi.multimesh.instance_count > 0


# Uploads the pending buffers smoothly (capped by key count & budget during motion).
func _upload() -> void:
	var t0 := Time.get_ticks_usec()
	# Upload close-up LOD0 keys together in one frame so buildings and their terrace plinths never arrive
	# separated by dozens of frames; keep distant LOD1 keys sliced to avoid upload spikes.
	var rs := GraphicsQuality.range_scale()
	var empty_idx := PackedInt32Array()
	var did_near := false
	var paused_now: bool = bool(main.state.get("paused", false))
	var burst := _initial_upload and paused_now
	var near_done := 0
	while not _pending.is_empty() and String(_pending[0]).ends_with("LOD0"):
		if near_done > 0 and not burst and Time.get_ticks_usec() - t0 >= UPLOAD_US:
			break
		var mk_n: String = _pending.pop_front()
		_pending_set.erase(mk_n)
		var kn := mk_n.substr(0, mk_n.length() - 5)
		if _fill(mk_n, _near_by_key.get(kn, empty_idx), rs):
			did_near = true
			near_done += 1
	if did_near and not burst and Time.get_ticks_usec() - t0 >= UPLOAD_US:
		main._prof("places_upload", t0)
		return
	var far_done := 0
	while not _pending_far_road_buckets.is_empty():
		var fentry: Array = _pending_far_road_buckets.pop_front()
		var far_arr: Array = fentry[1]
		_rebuild_far_road_bucket(int(fentry[0]), far_arr, String(fentry[2]), fentry[3])
		if not far_arr.is_empty():
			far_done += 1
		if not burst and (far_done >= 1 or Time.get_ticks_usec() - t0 >= UPLOAD_US):
			main._prof("places_upload", t0)
			return
	var road_done := 0
	while not _pending_near_road_buckets.is_empty():
		var entry: Array = _pending_near_road_buckets.pop_front()
		_rebuild_near_road_bucket(int(entry[0]), entry[1], String(entry[2]))
		road_done += 1
		if not burst and (road_done >= 1 or Time.get_ticks_usec() - t0 >= UPLOAD_US):
			main._prof("places_upload", t0)
			return
	var budget := UPLOAD_US_INIT if _initial_upload else UPLOAD_US
	var max_items := 999 if burst else (0 if did_near else 12)
	var uploaded := 0
	while not _pending.is_empty() and uploaded < max_items and (uploaded == 0 or Time.get_ticks_usec() - t0 < budget):
		var mk: String = _pending.pop_front()
		_pending_set.erase(mk)
		var k := mk.substr(0, mk.length() - 5)
		var by: Dictionary = _near_by_key if mk.ends_with("LOD0") else _by_key
		if _fill(mk, by.get(k, empty_idx), rs):
			uploaded += 1
	if _pending.is_empty() and _pending_far_road_buckets.is_empty() and _pending_near_road_buckets.is_empty():
		_initial_upload = false
	main._prof("places_upload", t0)


func _flush_uploads() -> void:
	var rs := GraphicsQuality.range_scale()
	var empty_idx := PackedInt32Array()
	while not _pending_far_road_buckets.is_empty():
		var fentry: Array = _pending_far_road_buckets.pop_front()
		_rebuild_far_road_bucket(int(fentry[0]), fentry[1], String(fentry[2]), fentry[3])
	while not _pending_near_road_buckets.is_empty():
		var entry: Array = _pending_near_road_buckets.pop_front()
		_rebuild_near_road_bucket(int(entry[0]), entry[1], String(entry[2]))
	while not _pending.is_empty():
		var mk: String = _pending.pop_front()
		_pending_set.erase(mk)
		var k := mk.substr(0, mk.length() - 5)
		var by: Dictionary = _near_by_key if mk.ends_with("LOD0") else _by_key
		_fill(mk, by.get(k, empty_idx), rs)
	_initial_upload = false


# Fills one mesh's buffer from chunk indices (unless it already holds just those). Returns true if GPU buffer changed.
func _fill(mk: String, chunk_indices: PackedInt32Array, rs := -1.0) -> bool:
	var inst := _mmi[mk] as MultiMeshInstance3D
	var mm := inst.multimesh
	var k := mk.substr(0, mk.length() - 5)
	var n := chunk_indices.size()
	var nc := _chunks.size()
	var sig := _empty_sig
	if n > 0:
		var h: int = 0
		var valid := 0
		for i in n:
			var ci := chunk_indices[i]
			if ci < 0 or ci >= nc:
				continue
			var cid: int = int(_chunks[ci]["id"])
			h = cid * 1000003 if valid == 0 else h * 31 + cid
			valid += 1
		if valid > 0:
			sig = "%d:%d" % [h, valid]
	if sig == _mk_sig.get(mk, "-"):
		return false
	_mk_sig[mk] = sig
	if sig == _empty_sig:
		var prev_empty := mm.instance_count
		if prev_empty != 0:
			mm.instance_count = 0
			instances_drawn -= prev_empty
		if inst.visible:
			inst.visible = false
		return prev_empty != 0
	var bufs: Array = []
	var offsets := PackedVector3Array()
	var box := AABB()
	var has_box := false
	for i in n:
		var ci := chunk_indices[i]
		if ci < 0 or ci >= nc:
			continue
		var ch: Dictionary = _chunks[ci]
		var items: Dictionary = ch["items"]
		if not items.has(k):
			continue
		bufs.append(items[k])
		# Both float32 and near each other: the difference is exact.
		offsets.append((ch["centre"] as Vector3) - _draw_at)
		var cb: AABB = ch["bounds"]
		if has_box:
			box = box.merge(cb)
		else:
			box = cb
			has_box = true
	var prev_count := mm.instance_count
	var count: int = main.sim.upload_place_multimesh(mm, bufs, offsets)
	inst.position = _draw_at
	instances_drawn += count - prev_count
	var rs_val := rs if rs > 0.0 else GraphicsQuality.range_scale()
	inst.visible = count > 0 and _tier_visible(mk, rs_val)
	if count > 0 and has_box:
		box.position -= _draw_at
		inst.custom_aabb = box.grow(0.002)
	return true


func set_shadow_altitude(altitude: float) -> void:
	var want := altitude < 0.004 and GraphicsQuality.level() == GraphicsQuality.HIGH
	if want == _shadows_low_alt:
		return
	_shadows_low_alt = want
	var mode := GeometryInstance3D.SHADOW_CASTING_SETTING_ON if want else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	for inst in _shadow_lod0_nodes:
		inst.cast_shadow = mode


# Each node's distance band in world units (lod_near, lod_far, foliage_blend, fade_out).
func _set_ranges() -> void:
	# Camera band changes still reassign visible chunks. Only a new radius
	# or preset changes the model ranges. Altitude updates casters separately.
	var quality := GraphicsQuality.level()
	if _planet_km == _range_radius and quality == _range_quality:
		return
	_range_radius = _planet_km
	_range_quality = quality
	var rs := GraphicsQuality.range_scale()
	_shadow_lod0_nodes.clear()
	for mk in _mmi:
		var key := String(mk)
		var item_key := key.substr(0, key.length() - 5)
		var spec: Array = TIERS[_tier_name(item_key)]
		var lod0 := key.ends_with("LOD0")
		var d0 := float(spec[0]) * rs
		var d1 := float(spec[1]) * rs
		var b0 := float(spec[2]) * rs
		var b1 := float(spec[3]) * rs
		var fo := float(spec[4]) * rs
		var inst: MultiMeshInstance3D = _mmi[mk]
		# Only close architecture casts on High at close altitude. Keep crowds, fields, distant
		# buffers and small props out of the shadow passes.
		var model_key := SceneryAssets.whole(item_key.trim_prefix(NEAR_MARK))
		var building := model_key.begins_with("tree_") or model_key.get_slice("/", 0) in ["quarters", "commons", "hall", "hut", "seats", "town_house", "homestead", "granary", "warehouse"]
		var detailed := lod0 and building and GraphicsQuality.level() == GraphicsQuality.HIGH
		if detailed:
			_shadow_lod0_nodes.append(inst)
		inst.lod_bias = 4.0 if detailed else 1.0
		if lod0 and not detailed and GraphicsQuality.level() == GraphicsQuality.HIGH \
				and _tier_name(item_key) in ["landmark", "building", "ruin", "prop_mid", "near", "near_low"]:
			detailed = true   # in an evening light whatever stands up throws a long shadow
			_shadow_lod0_nodes.append(inst)
		inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if (detailed and _shadows_low_alt) else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		inst.set_instance_shader_parameter("lod_near", 0.0 if lod0 else d0 / _planet_km)
		inst.set_instance_shader_parameter("lod_far", (d0 if lod0 else d1) / _planet_km)
		inst.set_instance_shader_parameter("foliage_blend", Vector2(0.0 if lod0 else b0, b0 if lod0 else b1) / _planet_km)
		inst.set_instance_shader_parameter("fade_out", 0.0 if lod0 else fo / _planet_km)
	for mat in [_far_road_mat, _near_road_mat]:
		if mat != null:
			(mat as ShaderMaterial).set_shader_parameter("planet_km", _planet_km)
			(mat as ShaderMaterial).set_shader_parameter("road_handoff_km", Vector2(ROAD_HANDOFF_MIN_KM, ROAD_HANDOFF_MAX_KM) * rs)
