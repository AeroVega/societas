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
	"landmark":      [ 60.0, 920.0, 10.0, 80.0, 90.0],
	"building":      [ 45.0, 820.0,  8.0, 75.0, 85.0],
	"ruin":          [ 45.0, 880.0,  8.0, 80.0, 90.0],
	"field":         [ 50.0, 840.0,  8.0, 70.0, 80.0],
	"road":          [ 35.0, 600.0,  6.0, 45.0, 45.0],
	"boats_harbour": [ 60.0, 960.0, 10.0, 90.0, 90.0],
	"prop_mid":      [ 30.0, 620.0,  5.0, 40.0, 45.0],
	"prop_fine":     [ 20.0, 500.0,  4.0, 30.0, 35.0],
}
const NEAR_EDGE_KM := 60.0
const ROAD_EDGE_KM := 40.0
const NEAR_IN := 1.05               # a chunk joins the near buffers inside this many times its LOD0 distance
const NEAR_OUT := 1.12              # and leaves them beyond this
const ROAD_HANDOFF_MIN_KM := 195.0
const ROAD_HANDOFF_MAX_KM := 290.0
const UPLOAD_US := 1400             # live buffer upload budget a frame (µs)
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
# Existing street plans use 0.12 layout units per metre. Convert offsets
# separately from mesh dimensions, including the pitch of adjoining walls.
const PLAN_PER_M := 0.12
const PLACE_SCALE := SceneryAssets.KM_PER_M / PLAN_PER_M
const DRY_MIN_M := 1.5              # land is where the drawn ground stands this far above the sea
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
const PLINTH_FAMILIES := ["hut", "quarters", "commons", "town_house", "granary", "warehouse", "hall", "seats",
	"dwellings", "farmsteads", "commerce", "industry", "care", "civic", "culture"]
const PLINTH_MIN_H := 2.0
# Layouts that lie on or are dug into the ground, whatever their props: never put on a plinth.
const PLINTH_NEVER := ["culture/amphitheatre", "culture/ball_court", "culture/dance_ground", "culture/stadium",
	"civic/council_fire", "commerce/trading_ground", "commerce/market_stalls", "seats/council_ring",
	"dwellings/cliff_dwelling", "dwellings/dugout", "dwellings/pit_house", "dwellings/rock_shelter",
	"dwellings/windbreak_camp", "dwellings/nomad_camp", "dwellings/tipi_camp", "dwellings/grass_huts",
	"farmsteads/earth_ovens", "farmsteads/grain_pits", "farmsteads/shell_midden", "farmsteads/terraced_paddies",
	"farmsteads/threshing_floor", "farmsteads/apiary", "industry/adit_mine", "industry/ochre_pit",
	"industry/hide_frames", "industry/solar_array", "industry/salt_works"]
const RIGID_RELIEF := 0.35          # what isn't levelled is set into the slope: buried uphill at most this share of its height
const PLINTH_COVER := 0.7

const INHABITED := 1
const LEAN := 2
const HUNGRY := 4
const BURNED := 8
const ABANDONED := 16
const BOB := 64
const SWAY := 128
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
const GOOD_LOCAL_KEYS := {0: "cargo/grain_local", 2: "cargo/fish_local", 4: "cargo/timber_local"}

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
const NEAR_ROAD_BUCKETS := 16
var _pending_far_roads: Array = []  # deferred ArrayMesh arrays for _far_roads (avoids stacking uploads)
var _pending_near_road_buckets: Array = []  # queued [bucket_idx, PackedInt32Array, sig] for sliced near-road rebuilds
var _near_road_buckets: Array[MeshInstance3D] = []
var _near_road_sigs := PackedStringArray()
var _empty_sig := ""                # cached signature for empty chunk list
var _model_bounds := {}             # base model key -> bounds shared by both levels of detail
var _feet := {}                     # base model key of a building to level -> [its base's footprint (Rect2, x and z), its lowest y]
var _tier_lod1_nodes := {}          # "prop_fine" | "prop_mid" | "road" -> Array[MultiMeshInstance3D]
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
var _ranges_key := ""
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
var _built := 0
var _publish_at := 0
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
var _village_layouts := {}          # group id -> village layout anchor dictionary
var _harbour_layouts := {}          # group id -> harbour layout anchor dictionary
var town_layouts := {}              # merged group id -> complete town + port layout for TownActivityView
var layouts_serial := 0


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
	for key in SceneryAssets.keys():
		var fam: String = key.get_slice("/", 0)
		if key.ends_with("CARD") or fam == "boulders":
			continue
		var mat: ShaderMaterial = stone
		if fam in ["hut", "hall", "granary", "warehouse", "town_house", "quarters", "commons", "workshop", "seats"] \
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
	var plinth := _plinth_mesh()
	_make(PLINTH_KEY + "/LOD0", stone, plinth)
	_make(PLINTH_KEY + "/LOD1", stone, plinth)
	_far_road_mat = ShaderMaterial.new()
	_far_road_mat.shader = load("res://assets/shaders/far_road.gdshader")
	_far_road_mat.render_priority = -25   # on the ground: under the air (air_view.gd, -20)
	_far_roads = MeshInstance3D.new()
	_far_roads.name = "FarRoads"
	_far_roads.material_override = _far_road_mat
	_far_roads.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_far_roads.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	_far_roads.visible = false
	add_child(_far_roads)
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
	var base_key := key.substr(0, key.length() - 5)
	var bounds := mm.mesh.get_aabb()
	if _model_bounds.has(base_key):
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
	if key.ends_with("LOD0") and base_key.get_slice("/", 0) in PLINTH_FAMILIES and not base_key in PLINTH_NEVER and mm.mesh.get_aabb().size.y >= PLINTH_MIN_H:
		var feet := _footing(mm.mesh)
		if feet.size() > 0:
			_feet[base_key] = feet
	if key.ends_with("LOD1"):
		var t := _tier_name(key.substr(0, key.length() - 5))
		if t in ["prop_fine", "prop_mid", "road"]:
			if not _tier_lod1_nodes.has(t):
				_tier_lod1_nodes[t] = []
			(_tier_lod1_nodes[t] as Array).append(inst)


static func _tier_name(item_key: String) -> String:
	var fam := item_key.get_slice("/", 0)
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
	if fam in ["town_props", "people", "vehicles"]:
		return "prop_fine"
	return "building"


static func _is_mid_bucket(item_key: String) -> bool:
	var t := _tier_name(item_key)
	return t == "prop_mid" or t == "prop_fine" or t == "road"


func _exit_tree() -> void:
	_join_batch()


func _join_batch() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func clear() -> void:
	_join_batch()
	_new_chunks.clear()
	_new_ruins.clear()
	_ports.clear()
	_port_layouts.clear()
	_published.clear()
	_chunks_dirty = false
	_focus = Vector3.ZERO
	_layout_due = {}
	main.sim.places_reset_diff()
	main.sim.reset_place_band_sigs(true)
	main.sim.sync_solid_clearance(clearance_serial, 6.0 / _planet_km, PackedVector3Array(), PackedVector3Array())
	main.sim.sync_road_clearance(clearance_serial, 6.0 / _planet_km, PackedVector3Array(), PackedVector3Array())
	_chunks.clear()
	_centres = PackedVector3Array()
	_radii = PackedFloat32Array()
	_tier_masks = PackedInt32Array()
	_scan_eye = Vector3.ZERO
	_scan_forward = Vector3.ZERO
	_slots.clear()
	_jobs.clear()
	_ctx = {}
	_due = {}
	_near.clear()
	_mid.clear()
	_by_key.clear()
	_near_by_key.clear()
	_pending.clear()
	_pending_set.clear()
	_pending_far_roads.clear()
	_pending_near_road_buckets.clear()
	_initial_upload = false
	_biomes_geo = ""
	_far_roads_dirty = false
	if _far_roads != null:
		_far_roads.mesh = null
		_far_roads.visible = false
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
	clearance_serial += 1
	_village_layouts.clear()
	_harbour_layouts.clear()
	town_layouts.clear()
	layouts_serial += 1
	for k in _mmi:
		var inst := _mmi[k] as MultiMeshInstance3D
		inst.multimesh.instance_count = 0
		inst.visible = false
	instances_drawn = 0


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
static func local_home(vkey: String, craft: int, biome: int, wall: int, short_of_timber: bool, way: int, r: float) -> String:
	var hut := vkey == "hut/settled"
	var house := vkey == "town_house/timber" or vkey == "town_house/cottage" or vkey == "commons/lodge"
	if not hut and not house:
		return vkey
	if hut:
		if way == 2 and biome in [5, 7] and r < 0.8:
			return "hut/yurt"            # felt on the steppe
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
static func harbour_boat(base: String, craft: int, biome: int, k: int, r: float) -> String:
	if craft == 2:
		if k != 0 or base != "boats/moored":
			return base
		if biome in ARID_BIOMES or biome == 12:
			return "boats/dhow"
		return "boats/junk" if biome in [13, 14] else "boats/cog"
	var local := 0.8 if craft == 0 else 0.45
	if biome in [3, 4] and r < local:
		return "boats/kayak"
	if biome in TROPICAL_BIOMES and r < local:
		return "boats/outrigger"
	if biome in ARID_BIOMES and r < local:
		return "boats/reed"
	return "boats/dugout" if craft == 0 else base


# The cart on a harbour's quay: a travois (a sledge in the cold) where the craft is simple, an ox
# cart where it is skilled, the handcart between.
static func harbour_cart(craft: int, biome: int) -> String:
	if craft == 0:
		return "vehicles/sledge" if biome in COLD_BIOMES else "vehicles/travois"
	return "vehicles/ox_cart" if craft == 2 else "vehicles/handcart"


static func _good_bucket(v: float) -> int:
	return 0 if v < 4.0 else (1 if v < 25.0 else (2 if v < 120.0 else 3))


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
	var row := false      # a town's row house (_dense_block): its lane keeps it clear of its neighbours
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
	if not moved and not diff.changed:
		return
	for gid in diff.removed_groups:
		_remove_slot("g%d" % gid)
		_village_layouts.erase(gid)
	for gid in diff.removed_caches:
		_remove_slot("cache%d" % gid)
	for slot in diff.removed_ruins:
		_remove_slot(slot)
	for k in ruin_sites.keys():
		if not diff.live_ruin_keys.has(k):
			ruin_sites.erase(k)
			ruin_serial += 1
	var target: Vector3 = main.rig.target
	for i in diff.dirty_groups.size():
		var gid: int = diff.dirty_groups[i]
		_jobs.append(["g%d" % gid, diff.dirty_group_sigs[i], "village", gid, target.distance_to(diff.dirty_group_centres[i])])
	for i in diff.dirty_caches.size():
		var gid: int = diff.dirty_caches[i]
		_jobs.append(["cache%d" % gid, diff.dirty_cache_sigs[i], "cache", gid, target.distance_to(diff.dirty_cache_centres[i])])
	for r in diff.dirty_ruins:
		_jobs.append([r[0], r[1], "ruin", [so.marks[r[2]], r[3]], target.distance_to(r[4])])
	if moved or diff.harbours_dirty:
		_jobs.append(["harbours", diff.harbours_sig, "harbours", null, 0.0])
	if moved or diff.roads_dirty:
		_jobs.append(["roads", diff.roads_sig, "roads", null, 0.0])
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
			_chunks = _published.chunks
			_centres = _published.centres
			_radii = _published.radii
			_tier_masks = _published.tier_masks
			main.sim.sync_place_chunk_index(_key_tier_bits, _published.chunk_ids, _centres, _radii,
				_tier_masks, _published.flags, _published.chunk_key_starts, _published.chunk_keys)
			if _published.has("solid_boxes"):
				var sb: Array = _published.solid_boxes
				var ssig := "%d:%d:%d" % [(sb[0] as PackedVector3Array).size(), hash(sb[0]), hash(sb[1])]
				if ssig != _last_solid_sig:
					_last_solid_sig = ssig
					clearance_serial += 1
					view.sync_farms()
			elif was_empty:
				view.sync_farms()
			harbours = _published.harbours
			_harbour_layouts = _published.harbour_layouts
			town_layouts = _published.town_layouts
			layouts_serial += 1
			if _published.has("roads_arrays"):
				if was_empty or main.state.get("paused", false):
					_pending_far_roads.clear()
					_rebuild_far_roads(_published.roads_arrays)
				else:
					_pending_far_roads = _published.roads_arrays
			_assign_bands(true, was_empty)
			_published = {}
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
		if j[2] == "village" or j[2] == "cache":
			ids.append(j[3])
	var groups := {}
	for entry in _ctx.sim.get_groups_for_layout(ids):
		groups[entry.group.id] = entry.group
		_ctx.activity[entry.group.id] = entry.activity
	for j in _jobs:
		if j[2] == "village" or j[2] == "cache":
			j[3] = groups[j[3]]
	_ctx["road_edges"] = _ctx.sim.get_trade_road_edges()
	_jobs.sort_custom(func(a, b):
		# Completed building footprints guide the ruins beside them and the road placement.
		var ra := _job_rank(String(a[2]))
		var rb := _job_rank(String(b[2]))
		if ra != rb:
			return ra < rb
		return a[4] < b[4])


func _build_batch() -> void:
	if _ctx.prepare:
		_ctx.prepare = false
		_prepare_jobs()
	var t0 := Time.get_ticks_usec()
	_built = 0
	while _built < _jobs.size() and Time.get_ticks_usec() - t0 < BATCH_US:
		var j: Array = _jobs[_built]
		var slot: String = j[0]
		if _solids == null:
			_solids = AssetClearance.new(6.0 / _planet_km)
		if _structure_solids == null:
			_structure_solids = AssetClearance.new(6.0 / _planet_km)
		if j[2] != "roads":
			_solids.remove(slot)
			_structure_solids.remove(slot)
			_solid_dirty = true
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
				if int(g.get("way", 0)) == 1:
					var h: PackedFloat32Array = _ctx.sim.map_samples(PackedVector3Array([c])).get("height_m", PackedFloat32Array())
					if h.size() > 0:
						h_here = h[0]
				var chunk := _chunk(c, {}, false)
				var gid := int(g["id"])
				var vlayout := _village(items, chunk, g, c, h_here, unit, biomes, _ctx.get("activity", {}).get(gid, {}))
				items = _on_land(items, slot)
				items = _trim_dense(items, vlayout.get("dense", []))
				vlayout.erase("dense")
				if vlayout.is_empty():
					_village_layouts.erase(gid)  # a band or camp: no town for the activity layer
				else:
					items = _streets(items, chunk, g, c, unit, stretches)
					_finish_village_layout(gid, vlayout, items)
				list = [chunk]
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
				var split := _filter_harbour_items(items, slot)
				items = split[0]
				_place(split[1])
			"ruin":
				_ruin(j[3][0], j[3][1], items, biomes, unit, list)
				items = _on_land(items, slot)
			"roads":
				# The roads are laid in pieces across frames.
				if not _roads_part(j, t0, BATCH_US):
					break
				list = j[7]
		_jobs[_built] = null # release the job and its group data on this worker
		_built += 1
		_place(items)
		_place_stretches(stretches)
		_new_chunks[slot] = {"chunks": list}
		_chunks_dirty = true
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
	_published = {"chunks": chunks, "centres": centres, "radii": radii, "tier_masks": tier_masks,
		"chunk_ids": chunk_ids, "flags": flags, "chunk_key_starts": chunk_key_starts, "chunk_keys": chunk_keys,
		"harbours": harbours_copy, "harbour_layouts": harbour_layouts_copy, "town_layouts": merged_town_layouts,
		"solid_dirty": _solid_dirty}
	if _solid_dirty and _solids != null:
		var boxes := _solids.export_boxes()
		_ctx.sim.sync_solid_clearance(clearance_serial + 1, 6.0 / _planet_km, boxes[0], boxes[1])
		_published["solid_boxes"] = boxes
		_solid_dirty = false
	if _far_roads_dirty:
		_far_roads_dirty = false
		var boxes := _road_solids.export_boxes()
		_ctx.sim.sync_road_clearance(clearance_serial + 1, 6.0 / _planet_km, boxes[0], boxes[1])
		_published["roads_arrays"] = _ctx.sim.build_far_road_mesh(_planet_km)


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


func _rebuild_town_layouts() -> void:
	town_layouts = _build_town_layouts(_village_layouts, _harbour_layouts)
	layouts_serial += 1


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
	_early(items, chunk, g, c, f, unit, biome, rot)
	if home == Home.BAND or home == Home.CAMP:
		# Bands and camps keep their camp art (no square, boardwalk, lanterns or yard) and set up their work ground.
		_signatures(items, chunk, g, c, f, unit, biome, rot, CAMP_SIGNATURE_R, era, styles, flags)
		return {}
	var ring := 1.55 + 0.24 * float(HOMES_BASE[ht3])
	var layout := {"id": id, "cell": cell, "biome": biome, "site": c, "square_pos": c, "pop": pop,
		"storehouse_pos": c, "workshops": [], "homes": [], "act": act}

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

	# Specialty / active workshops (timber, fiber, salt) from TownFlow seasonal production.
	var spec := int(act.get("specialty", -1))
	var made: PackedFloat64Array = act.get("season_made", PackedFloat64Array())
	var shift_bits := int(act.get("local_shift_goods", 0))
	var ws_specs := [[4, "workshop/timber", rot - 1.75], [5, "workshop/fiber", rot + 2.55], [3, "workshop/salt", rot - 2.65]]
	var ws_r := 2.05 if has_hall else 1.65
	for entry in ws_specs:
		var gk := int(entry[0])
		var m_val := float(made[gk]) if gk < made.size() else 0.0
		if spec == gk or m_val > 8.0 or (shift_bits & (1 << gk)) != 0:
			var wang := float(entry[2])
			var wxy := Vector2(cos(wang), sin(wang)) * ws_r
			var ws := _fed(_item(String(entry[1]), c, f, wxy.x, wxy.y, unit * 0.88, 0.0, cell, biome, id * 17 + gk, flags), id)
			ws.face = c
			items.append([chunk, ws])
			(layout["workshops"] as Array).append(ws.dir)
			if m_val > 2.0:
				var wk_xy := wxy * 0.78
				var wk := _item("people/worker", c, f, wk_xy.x, wk_xy.y, unit * 1.12, 0.0, -1, biome, id * 19 + gk, 0.0)
				_face_neg_z(wk, wk.dir, ws.dir)
				items.append([chunk, wk])
				if gk == 4:
					var tl_xy := wxy + Vector2(-sin(wang), cos(wang)) * 0.55
					items.append([chunk, _item("cargo/timber_local", c, f, tl_xy.x, tl_xy.y, unit * 1.0, wang, cell, biome, id + gk, 0.0)])

	# Residential homes: mix of town_houses, cottages and huts matching honest settlement size.
	var base_homes := maxi(1, HOMES_BASE[ht3] - int(way == 0))
	var lanes := 3 + maxi(0, home_tier - 3)   # cities pack the extra homes into more lanes
	var n_homes := residential_count(g)
	var ring_homes := 0 if level >= 3 else n_homes   # a town's rows (_core_rows) stand for its ring
	for k in ring_homes:
		var a := rot + TAU * (float(k) + 0.35 * _hash(id, k + 7)) / base_homes
		var r := ring * (0.82 + 0.42 * _hash(id, k + 31)) if home_tier >= 1 else 0.0
		if k >= base_homes:
			var extra := k - base_homes
			var lane := extra % lanes
			var row := extra / lanes
			a = rot + TAU * float(lane) / float(lanes) + (0.11 if row % 2 == 0 else -0.11)
			r = ring + 1.45 + float(row / 2) * (1.12 if home_tier < 4 else 0.9) + 0.25 * _hash(id, k + 31)
		var vkey := "hut/" + ("worn" if empty and _hash(id, k + 53) < 0.6 else "settled")
		var hscale := unit * lerpf(0.90, 1.08, _hash(id, k))
		if home_tier >= 1 and (home_tier >= 2 or k % 2 == 0):
			if empty and _hash(id, k + 53) < 0.5:
				vkey = "hut/worn"
			elif k % 3 == 0 and (home_tier >= 2 or _hash(id, k + 17) < 0.6):
				vkey = "town_house/timber"
				hscale = unit * lerpf(0.84, 0.96, _hash(id, k))
			else:
				vkey = "town_house/cottage"
				hscale = unit * lerpf(0.86, 0.98, _hash(id, k))
		if vkey.begins_with("town_house/"):
			var plan := quarter_plan(population_tier, n_homes, k)
			if plan != "":
				vkey = "quarters/" + plan
				hscale = unit * lerpf(0.84, 0.94, _hash(id, k))
			elif k % 3 != 2 and _ctx.look.roof_form(pid) == PeopleLook.Roof.GABLE:
				vkey = "commons/lodge"
		var hv := odd_home(vkey, _ctx.otherworld, biome, _hash(id, k + 433), _hash(id, k + 457))
		if hv == vkey:
			hv = era_home(vkey, era, styles, way, _hash(pid if pid >= 0 else id, 613 + k % 3), _hash(id, k + 601))
		if hv == vkey:
			hv = local_home(vkey, craft, biome, people_wall, short_of_timber, way, _hash(id, k + 389))
		if hv == vkey:
			hv = home_variant(vkey, craft, home_tier, biome, bool(g.get("on_river", false)), _hash(id, k + 211))
		if hv != vkey:
			vkey = hv
			var sc: Array = HOME_SCALE.get(vkey, ODD_HOME_SCALE.get(vkey, []))
			if not sc.is_empty():
				hscale = unit * lerpf(sc[0], sc[1], _hash(id, k))
			elif vkey.begins_with("dwellings/"):
				hscale = unit * minf(1.0, ERA_HOME_FIT_M / maxf(StructureCatalogue.extent_m(vkey), 1.0)) * lerpf(0.92, 1.0, _hash(id, k))
		if home_tier >= 1 and g.get("farming", false) and k % 2 == 0:
			var garden := Vector2.from_angle(a + 0.21) * (r + 0.62)
			items.append([chunk, _item("commons/garden", c, f, garden.x, garden.y,
				unit * 1.18, a, cell, biome, id * 31 + k, 0)])
		var it := _fed(_item(_form(vkey, pid), c, f, cos(a) * r, sin(a) * r, hscale, 0.0, cell, biome, id * 31 + k, flags), id)
		it.face = c
		items.append([chunk, it])
		(layout["homes"] as Array).append(it.dir)
		if home_tier >= 1 and k % 3 == 1:
			var f_xy := Vector2(cos(a), sin(a)) * (r + 0.58)
			items.append([chunk, _item("town_props/fence", c, f, f_xy.x, f_xy.y, unit * 0.9, a + PI * 0.5, cell, biome, id + k, 0.0)])
		if home_tier >= 1 and (k == 0 or (n_homes >= 5 and k == n_homes / 2)):
			var l_xy := Vector2(cos(a), sin(a)) * (r - 0.55)
			var l_it := _item("town_props/lantern", c, f, l_xy.x, l_xy.y, unit * 1.15, 0.0, cell, biome, id * 41 + k, float(LANTERN))
			_face_neg_z(l_it, l_it.dir, c)
			items.append([chunk, l_it])

	# Additional compact frontages can fit behind the square. Keep the
	# outer streets in place if terrain or the civic buildings block them.
	var infill := clampi(n_homes - base_homes, 0, 6) if ring_homes > 0 else 0
	for block in infill:
		var a := rot + TAU * (float((block % 2) * 3 + block / 2) + 0.35) / 6.0
		var r := 2.42 + 0.12 * _hash(id, block + 31)
		var row_key := _form("quarters/row", pid)
		var frontage := _fed(_item(row_key, c, f, cos(a) * r, sin(a) * r, unit * 0.74,
			0.0, cell, biome, id * 37 + block, flags), id)
		frontage.face = c
		items.append([chunk, frontage])
		(layout["homes"] as Array).append(frontage.dir)

	var dense: Array = []
	if level >= 3:   # a town by rank (settlements.h) lays its homes in rows
		dense.append(_core_rows(items, chunk, g, c, f, unit, level, biome, flags, rot))
		for it in (dense[0][1] as Array).slice(0, 14):   # the town's activity (walkers, carts) keeps to its nearest homes
			(layout["homes"] as Array).append((it as Item).dir)
	if not dense.is_empty():
		layout["dense"] = dense

	# Granaries where they farm; worn when the stores are nearly gone.
	if way == 1 or home == Home.VILLAGE:
		var n_gran: int = [1, 1, 2, 3][lv3]
		for k in n_gran:
			var a := rot + PI + 0.65 * k
			var r := ring + 0.95
			var gkey := "granary/worn" if empty else odd_granary(local_granary(craft, biome, people_wall), _ctx.otherworld, biome,
				_hash(id, k + 461), _hash(id, k + 467))
			items.append([chunk, _fed(_item(gkey, c, f, cos(a) * r, sin(a) * r, unit * float(GRANARY_SCALE.get(gkey, 1.0)), a, cell, biome, id + k, flags), id)])
	# Pens where they herd (and one at a farming village of some size), each with the village's herd
	# in it: most of a village's pens keep its main herd (Living Resources: the kind it lives by),
	# the rest another kind it holds, or another of its land's animals of the same kind.
	var n_pens: int = [1, 2, 3, 4][lv3] if way == 2 else 0
	var herd := int(g.get("herd", -2))
	var others: Array[int] = []
	for kind in [4, 5, 6]:
		if kind != herd and (int(g.get("tamed", 0)) >> kind) & 1:
			others.append(kind)
	for k in n_pens:
		var a := rot + 2.2 + 1.0 * k
		var r := ring + 1.95 + 0.55 * k
		var pkey := "livestock_pen/worn"
		if not empty:
			var main := k == 0 or _hash(id, k + 487) < 0.6
			var hr := _hash(id, 479) if main else _hash(id, k + 491)
			var kind := herd
			if not main and herd >= 0 and not others.is_empty():
				kind = others[int(_hash(id, k + 509) * others.size()) % others.size()]
			pkey = odd_pen(local_pen(way, biome, h_here, hr, kind), _ctx.otherworld, biome, _hash(id, k + 499), _hash(id, k + 503))
		items.append([chunk, _item(pkey, c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id + 7 * k, 0)])
	if way == 1:
		if level >= 3 and not (int(g.get("practices", 0)) & (1 << PALISADES)):
			var ga := rot + PI * 1.5
			items.append([chunk, _item("walls/gate_wall", c, f, cos(ga) * (ring + 1.2), sin(ga) * (ring + 1.2), unit, ga + PI * 0.5, cell, biome, 3, 0)])
	_culture(items, chunk, g, c, f, ring, rot, unit, cell, biome)
	# The structures it sets up beyond its homes: past the pens, or past a town's rows.
	var sig_r := ring + SIGNATURE_GAP
	if not dense.is_empty():
		sig_r = maxf(sig_r, _dense_reach(int(dense[0][0]), 2.7) + 0.6)
	_signatures(items, chunk, g, c, f, unit, biome, rot, sig_r, era, styles, flags)
	# Shade trees in small groups on the edge of the yards. They yield
	# to every structure in the same clearance pass as the houses.
	var plants: Array = SceneryView.PLANTS.get(biome, [])
	if not plants.is_empty():
		var count := clampi(roundi(14 + 28 * float(plants[0])), 10, 40)
		for k in count:
			var angle := rot + TAU * _hash(id, 720 + k / 4) + _hash(id, 779 + k) * 0.42
			var r := ring * (0.78 + _hash(id, 830 + k) * 1.12)
			var species: Array = plants[1][0]
			var pick := _hash(id, 887 + k)
			for option in plants[1]:
				pick -= float(option[2])
				if pick <= 0.0:
					species = option
					break
			var key := "%s/%s" % [species[0], species[1]]
			items.append([chunk, _item(key, c, f, cos(angle) * r, sin(angle) * r,
				unit * lerpf(0.72, 1.0, _hash(id, 947 + k)), angle, cell, biome, id + k, SWAY)])
	return layout


# Towns and Cities: compact blocks of homes in brick-bonded rows along short lanes. `block` lays them
# around (qx, qy) (layout km from the site) at least `rmin` from it, nearest first. More positions are
# tried than `want`; _trim_dense keeps the first `want` that _on_land leaves standing, so a home the
# rivers or slopes refuse is replaced by the next position out (the dry side, the next row).
const LANE_STEP := 0.85          # along a lane, house to house: wall to wall, as in a town
const ROW_STEP := 1.2            # lane to lane: the houses back to back, a lane between
const DENSE_OVER := 1.7          # positions tried per home wanted
const ROW_CLAIM := 0.5           # the share of its world box a row house claims (see _on_land)


func _dense_ctx(g: Dictionary) -> Dictionary:
	var pid := int(g.get("people", -1))
	return {"id": int(g["id"]), "cell": int(g["cell"]), "pid": pid, "way": int(g.get("way", 0)), "craft": craft_tier(g),
		"wall": _ctx.look.wall_kind(pid),
		"short": int(g.get("stone", 0)) != 0 or (int(g.get("practices", 0)) & (1 << MASONRY)) != 0,
		"empty": float(g.get("stores_years", 1.0)) < 0.08, "gable": _ctx.look.roof_form(pid) == PeopleLook.Roof.GABLE,
		"river": bool(g.get("on_river", false))}


func _dense_block(items: Array, chunk: Dictionary, dctx: Dictionary, c: Vector3, f: Array, unit: float, biome: int,
		flags: float, qx: float, qy: float, rot: float, want: int, rmin: float, storehouses: bool, seed0: int) -> Array:
	var tries := ceili(float(want) * DENSE_OVER)
	var reach := _dense_reach(want, rmin)
	var spots: Array = []   # [distance, Vector2 along/across]
	var rows := ceili(reach / ROW_STEP)
	for j in range(-rows, rows + 1):
		var shift := 0.5 * LANE_STEP if j % 2 != 0 else 0.0
		for i in range(-ceili(reach / LANE_STEP), ceili(reach / LANE_STEP) + 1):
			var p := Vector2(float(i) * LANE_STEP + shift, float(j) * ROW_STEP)
			var d := p.length()
			# No lane runs through the well and market at the heart of a block; none lies past the reach.
			if d >= rmin and d <= reach:
				spots.append([d + 0.35 * _hash(seed0, i * 131 + j + 977), p])
	spots.sort_custom(func(a: Array, b: Array) -> bool: return a[0] < b[0])
	var id: int = dctx.id
	var ca := cos(rot)
	var sa := sin(rot)
	var out: Array = []
	var heart := _offset(c, f, qx, qy)
	for k in mini(tries, spots.size()):
		var p: Vector2 = spots[k][1]
		var x := qx + ca * p.x - sa * p.y
		var y := qy + sa * p.x + ca * p.y
		var key := "hut/worn" if dctx.empty and _hash(seed0, k + 53) < 0.5 else "town_house/cottage"
		var hscale := unit * lerpf(0.86, 0.98, _hash(seed0, k))
		if key == "town_house/cottage":
			if k % 3 == 0:
				key = "town_house/timber"
				hscale = unit * lerpf(0.84, 0.96, _hash(seed0, k))
			elif storehouses and k % 11 == 5:
				key = "town_house/storehouse"
				hscale = unit * 0.88
			elif k % 3 != 2 and dctx.gable:
				key = "commons/lodge"
		var hv := odd_home(key, _ctx.otherworld, biome, _hash(seed0, k + 433), _hash(seed0, k + 457))
		if hv == key:
			hv = local_home(key, dctx.craft, biome, dctx.wall, dctx.short, dctx.way, _hash(seed0, k + 389))
		if hv == key:
			hv = home_variant(key, dctx.craft, 3, biome, dctx.river, _hash(seed0, k + 211))
		if hv != key:
			key = hv
			var sc: Array = HOME_SCALE.get(key, ODD_HOME_SCALE.get(key, []))
			if not sc.is_empty():
				hscale = unit * lerpf(sc[0], sc[1], _hash(seed0, k))
		# The rows run along the lane; the houses on either side turn their doors to it.
		var it := _fed(_item(_form(key, dctx.pid), c, f, x, y, hscale, rot + (PI * 0.5 if p.y < 0.0 else -PI * 0.5),
			dctx.cell, biome, seed0 + k + 11, flags), id)
		it.row = true
		items.append([chunk, it])
		out.append(it)
	return out


# How far a _dense_block of `want` homes from `rmin` reaches (layout units), as it lays them out.
static func _dense_reach(want: int, rmin: float) -> float:
	var tries := ceili(float(want) * DENSE_OVER)
	return sqrt(float(tries) * LANE_STEP * ROW_STEP / PI) + rmin + 1.0


# After _on_land: of each block's positions keep the first `want` that stand (the nearest first), so the
# count survives where some were refused.
func _trim_dense(kept: Array, blocks: Array) -> Array:
	if blocks.is_empty():
		return kept
	var drop := {}
	var standing := {}
	for e in kept:
		standing[(e[1] as Item).get_instance_id()] = true
	for b in blocks:
		var n := 0
		for it in b[1]:
			if standing.has((it as Item).get_instance_id()):
				n += 1
				if n > int(b[0]):
					drop[(it as Item).get_instance_id()] = true
	if drop.is_empty():
		return kept
	return kept.filter(func(e: Array) -> bool: return not drop.has((e[1] as Item).get_instance_id()))


# A town's core: its homes (Town about 24, City 46, Great city 76) packed in rows around the square.
func _core_rows(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, f: Array, unit: float, level: int,
		biome: int, flags: float, rot: float) -> Array:
	var want: int = [24, 46, 76][clampi(level - 3, 0, 2)] - int(int(g.get("way", 0)) == 0)
	var made := _dense_block(items, chunk, _dense_ctx(g), c, f, unit, biome, flags, 0.0, 0.0, rot + 0.35, want, 2.7, true, int(g["id"]) * 67)
	return [want, made]


# Streets: how a place's buildings meet. Homes, stores and workshops used to stand round a square and
# along their rows with bare ground between them, each placed on its own. Now a street joins every
# doorstep to the nearest it can reach without crossing a wall, so a place reads as one connected
# thing: footpaths in a village (the ways models' ruts and grass strip, narrowed), paved lanes in a
# town or where a people built roads. The plan is made after the clearance pass, from the buildings
# that were kept, in layout units about the site, so a house the land refused leaves no path to nothing.
# It is a minimum spanning tree over the doorsteps, the square and the gates of a wall, each link kept
# only where a straight way clears every wall by STREET_CLEAR. Trees, gardens and fences that stand
# on a street give way to it. The streets carry no state of their own.
const STREET_OUT := 0.21            # a doorstep stands this far (layout units) off the wall it belongs to
const STREET_CLEAR := 0.10          # a street keeps this far from any wall
const STREET_LINK := 7.0            # no link is longer than this
const STREET_PIECE := 1.2           # a link is laid in pieces about this long (10 m), each fitted to the ground
const STREET_MERGE := 0.2           # doorsteps this close are one node
const STREET_TESTS := 6000          # visibility tests a place may spend (a place the walls cut apart stops here)
const STREET_FAMILIES := ["hut", "hall", "granary", "warehouse", "town_house", "quarters", "workshop", "seats", "livestock_pen"]
const STREET_YIELD := {"town_props/fence": 0.2, "commons/garden": 0.55}   # props that give way to a street, with their reach
const STREET_TREE_REACH := 0.4


static func _street_building(key: String) -> bool:
	var fam := key.get_slice("/", 0)
	if fam == "commons":
		return key != "commons/garden"
	return fam in STREET_FAMILIES or StructureCatalogue.FAMILIES.has(fam)


# One wall's footprint as the streets see it: [middle, model x axis, model z axis, half size], in layout units.
func _street_wall(it: Item, f: Array, unit: float) -> Array:
	var model: AABB = _model_bounds.get(it.key, AABB())
	if model.size == Vector3.ZERO:
		return []
	var basis := _item_basis(it)
	var ex := _plan_axis(f, basis.x)
	var ez := _plan_axis(f, basis.z)
	var k := it.scale / unit * PLAN_PER_M   # model metres to layout units
	var mid := it.at + ex * (model.get_center().x * k) + ez * (model.get_center().z * k)
	return [mid, ex, ez, Vector2(model.size.x, model.size.z) * 0.5 * k]


static func _plan_axis(f: Array, v: Vector3) -> Vector2:
	var n := v.normalized()
	var axis := Vector2(n.dot(f[2]), n.dot(f[1]))
	return axis.normalized() if axis.length_squared() > 1e-12 else Vector2.RIGHT


# Whether a way from a to b clears every wall by `margin`.
static func _street_free(a: Vector2, b: Vector2, walls: Array, margin: float) -> bool:
	for w: Array in walls:
		var mid: Vector2 = w[0]
		var half: Vector2 = w[3]
		if mid.distance_to(Geometry2D.get_closest_point_to_segment(mid, a, b)) > half.length() + margin:
			continue
		var ex: Vector2 = w[1]
		var ez: Vector2 = w[2]
		var pa := Vector2((a - mid).dot(ex), (a - mid).dot(ez))
		var pb := Vector2((b - mid).dot(ex), (b - mid).dot(ez))
		if _segment_in_box(pa, pb, half + Vector2(margin, margin)):
			return false
	return true


static func _street_inside(p: Vector2, walls: Array, margin: float) -> bool:
	for w: Array in walls:
		var mid: Vector2 = w[0]
		var half: Vector2 = w[3]
		if p.distance_to(mid) > half.length() + margin:
			continue
		var ex: Vector2 = w[1]
		var ez: Vector2 = w[2]
		var q := Vector2((p - mid).dot(ex), (p - mid).dot(ez))
		if absf(q.x) < half.x + margin and absf(q.y) < half.y + margin:
			return true
	return false


# Whether the segment pa..pb meets the box centred on the origin with half sizes `h`.
static func _segment_in_box(pa: Vector2, pb: Vector2, h: Vector2) -> bool:
	var d := pb - pa
	var t0 := 0.0
	var t1 := 1.0
	for i in 2:
		if absf(d[i]) < 1e-9:
			if absf(pa[i]) > h[i]:
				return false
			continue
		var ta := (-h[i] - pa[i]) / d[i]
		var tb := (h[i] - pa[i]) / d[i]
		t0 = maxf(t0, minf(ta, tb))
		t1 = minf(t1, maxf(ta, tb))
		if t0 > t1:
			return false
	return true


static func _uf_find(parent: Array, x: int) -> int:
	while int(parent[x]) != x:
		parent[x] = parent[int(parent[x])]
		x = int(parent[x])
	return x


# Incoming trade road directions (unit 2D vectors in the local east/north plane) that terminate near `c`.
func _road_approaches(c: Vector3, f: Array) -> Array[Vector2]:
	var out: Array[Vector2] = []
	var edges: Array = _ctx.get("road_edges", [])
	if edges.is_empty():
		return out
	var max_ang := 10.0 / _planet_km
	for e: Array in edges:
		var da: Vector3 = e[1]
		var db: Vector3 = e[2]
		var pts: PackedVector3Array = e[4]
		if pts.size() < 2:
			continue
		var toward := Vector3.ZERO
		if da.angle_to(c) < max_ang:
			toward = pts[1] - c
		elif db.angle_to(c) < max_ang:
			toward = pts[pts.size() - 2] - c
		else:
			continue
		var v := Vector2(toward.dot(f[2]), toward.dot(f[1]))
		if v.length_squared() < 1e-12:
			continue
		v = v.normalized()
		var dup := false
		for prev in out:
			if prev.dot(v) > 0.92:
				dup = true
				break
		if not dup:
			out.append(v)
	return out


# The streets of one place: lays them into `stretches` and returns `items` without what stands on them.
func _streets(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, unit: float, stretches: Array) -> Array:
	var f := RegionView.frame_at(c)
	var id := int(g["id"])
	var level := int(g.get("level", 2))
	var biome := maxi(0, SceneryView._biome(_ctx["biomes"], int(g["cell"])))
	var walls: Array = []
	var doors: Array = []
	var gates: Array = []
	var hub := Vector2.ZERO
	for e: Array in items:
		var it: Item = e[1]
		var fam := it.key.get_slice("/", 0)
		if (fam == "defences" or fam == "walls") and it.key.contains("gate"):
			gates.append(it.at)
			continue
		var is_wall := fam == "defences" or fam == "walls"
		if not (is_wall or it.key == "town_props/well" or _street_building(it.key)):
			continue
		var wall := _street_wall(it, f, unit)
		if wall.is_empty():
			continue
		walls.append(wall)
		if is_wall or it.key == "town_props/well":
			continue
		# Its door is the side it faces, or where it has none (pens, stores) the side toward the square.
		var mid: Vector2 = wall[0]
		var ex: Vector2 = wall[1]
		var ez: Vector2 = wall[2]
		var half: Vector2 = wall[3]
		var d := ez
		if it.face == Vector3.ZERO and not it.row and mid.length() > 0.5:
			d = -mid.normalized()
		doors.append(mid + d * (absf(d.dot(ex)) * half.x + absf(d.dot(ez)) * half.y + STREET_OUT))
	var nodes := PackedVector2Array()
	var candidates: Array = []
	if not _street_inside(hub, walls, STREET_CLEAR):
		candidates.append(hub)
	candidates.append_array(gates)
	candidates.append_array(doors)
	for p: Vector2 in candidates:
		if _street_inside(p, walls, STREET_CLEAR * 0.5):
			continue
		var fresh := true
		for q in nodes:
			if p.distance_to(q) < STREET_MERGE:
				fresh = false
				break
		if fresh:
			nodes.append(p)
	var approach_start := nodes.size()
	for v: Vector2 in _road_approaches(c, f):
		var perp := Vector2(-v.y, v.x)
		var proj_r := 2.0
		for w: Array in walls:
			var mid: Vector2 = w[0]
			var half: Vector2 = w[3]
			var reach := half.length()
			if absf(mid.dot(perp)) < reach + 1.2:
				proj_r = maxf(proj_r, mid.dot(v) + reach)
		var ap := v * (proj_r + 1.1)
		for _step in 3:
			if not _street_inside(ap, walls, STREET_CLEAR * 0.5):
				break
			ap += v * 0.9
		if _street_inside(ap, walls, STREET_CLEAR * 0.5):
			continue
		var fresh := true
		for q in nodes:
			if ap.distance_to(q) < STREET_MERGE:
				fresh = false
				break
		if fresh:
			nodes.append(ap)
	var n := nodes.size()
	if n < 2:
		return items
	var pairs: Array = []
	for i in n:
		for j in range(i + 1, n):
			var span := nodes[i].distance_to(nodes[j])
			var max_span := STREET_LINK * 2.0 if (i >= approach_start or j >= approach_start) else STREET_LINK
			if span <= max_span:
				pairs.append([span, i, j])
	pairs.sort_custom(func(a: Array, b: Array) -> bool: return a[0] < b[0])
	var parent: Array = []
	for i in n:
		parent.append(i)
	var links: Array = []
	var tests := 0
	for pr: Array in pairs:
		var ri := _uf_find(parent, pr[1])
		var rj := _uf_find(parent, pr[2])
		if ri == rj:
			continue
		tests += 1
		if tests > STREET_TESTS:
			break
		if _street_free(nodes[pr[1]], nodes[pr[2]], walls, STREET_CLEAR):
			parent[ri] = rj
			links.append(pr)
	if links.is_empty():
		return items

	var pave := level >= 3 or (level >= 2 and (int(g.get("practices", 0)) & (1 << ROADS)) != 0)
	var half_m := 1.45 if pave else 1.15
	var dirs := PackedVector3Array()
	var spans: Array = []   # [first dir index, count, is_approach]
	for l: Array in links:
		var a := nodes[l[1]]
		var b := nodes[l[2]]
		var pieces := maxi(1, ceili(float(l[0]) / STREET_PIECE))
		spans.append([dirs.size(), pieces + 1, int(l[1]) >= approach_start or int(l[2]) >= approach_start])
		for k in pieces + 1:
			var p := a.lerp(b, float(k) / pieces)
			dirs.append(_offset(c, f, p.x, p.y))
	var dry := _dry_points(dirs, 0.0)
	var half_dir := half_m / (_planet_km * 1000.0)
	for s in spans.size():
		var first: int = spans[s][0]
		var cnt: int = spans[s][1]
		var run := PackedVector3Array()
		for k in cnt:
			var i := first + k
			var ok := dry[i] != 0
			if ok and k > 0 and _road_over_river(_ctx.sim, dirs[i - 1], dirs[i], half_dir):
				if run.size() >= 2:
					_append_road_ribbon(chunk, run, half_m, pave, 0.92 if pave else (0.86 if spans[s][2] else 0.68), true, true)
				run.clear()
				continue
			if ok:
				run.append(dirs[i])
			else:
				if run.size() >= 2:
					_append_road_ribbon(chunk, run, half_m, pave, 0.92 if pave else (0.86 if spans[s][2] else 0.68), true, true)
				run.clear()
		if run.size() >= 2:
			_append_road_ribbon(chunk, run, half_m, pave, 0.92 if pave else (0.86 if spans[s][2] else 0.68), true, true)
	# Trees, gardens and fences that stand on a street give way to it.
	var reach := half_m * PLAN_PER_M
	return items.filter(func(e: Array) -> bool:
		var it: Item = e[1]
		var pad := -1.0
		if it.key.begins_with("tree_"):
			pad = STREET_TREE_REACH
		elif STREET_YIELD.has(it.key):
			pad = float(STREET_YIELD[it.key])
		if pad < 0.0:
			return true
		for l: Array in links:
			var a := nodes[l[1]]
			var b := nodes[l[2]]
			if it.at.distance_to(Geometry2D.get_closest_point_to_segment(it.at, a, b)) < reach + pad:
				return false
		return true)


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
const TERRACES := 13
const RUN_M := 8.0                   # one palisade or wall model's length
const HARBOUR_GAP := 0.5             # radians either side of the way to a harbour the palisade leaves open
const HARBOUR_NEAR_KM := 120.0       # a sea route's landing this near a village is its harbour


func _culture(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, f: Array, ring: float, rot: float, unit: float,
		cell: int, biome: int) -> void:
	var id := int(g["id"])
	var used := int(g.get("practices", 0))
	var stone := int(g.get("stone", 0))
	var beliefs := int(g.get("beliefs", 0))
	var level := clampi(int(g.get("level", 2)), 0, 3)
	var way := int(g.get("way", 0))
	# Peoples You Can Tell Apart: a practice's works show the style of the people it was learned from
	# (its own where none was borrowed): the shader reads that people's colours from the seed.
	var pl: PeopleLook = _ctx.look
	var pid := int(g.get("people", -1))
	# The palisade (or a drystone wall where timber is short) rings the huts, a gate toward the fields' gap.
	if used & (1 << PALISADES):
		var wall_r := ring + 1.2
		var run_km := RUN_M * PLAN_PER_M
		var n := maxi(6, ceili(TAU * wall_r / run_km))
		var ga := rot + PI * 1.5
		var kind := "defences/stone_wall" if stone & (1 << PALISADES) else "defences/palisade"
		# A people that builds in mudbrick raises an earth wall where the village's is of stone.
		if kind == "defences/stone_wall" and pl.wall_kind(pid) == PeopleLook.Wall.MUDBRICK and SceneryAssets.has("defences/earth_wall/LOD0"):
			kind = "defences/earth_wall"
		var who := pl.practice_style(pid, PALISADES)
		var s := TAU * wall_r / (float(n) * run_km)  # stretch the runs to close the ring
		var gaps := Array(_ctx.sim.harbour_bearings(c, _planet_km, HARBOUR_NEAR_KM))  # A Living Town: the dock road and boardwalk stay open
		var road_angles: Array[float] = []
		for v: Vector2 in _road_approaches(c, f):
			road_angles.append(atan2(v.y, v.x))
		if not road_angles.is_empty():
			ga = road_angles[0]
		for k in n:
			var a := ga + TAU * float(k) / n
			if gaps.any(func(b: float) -> bool: return absf(angle_difference(a, b)) < HARBOUR_GAP):
				continue
			if k > 0 and road_angles.any(func(b: float) -> bool: return absf(angle_difference(a, b)) < 0.22):
				continue
			var key := kind
			if k == 0 and kind == "defences/palisade":
				key = "defences/palisade_gate"
			var section := _item(key, c, f, cos(a) * wall_r, sin(a) * wall_r, unit * s, a, cell, biome, id + k, 0)
			section.row = true  # adjoining runs deliberately meet at the ends
			items.append([chunk, _styled(section, who)])
		if kind == "defences/stone_wall" and used & (1 << IRON) and level >= 3:
			var a := ga + PI * 0.5
			var r := wall_r - 0.55
			items.append([chunk, _styled(_item("forts/watchtower", c, f,
				cos(a) * r, sin(a) * r, unit, a, cell, biome, id + 291, 0), who)])
	# The plough at work in the fields.
	if used & (1 << PLOUGH) and way == 1:
		var who := pl.practice_style(pid, PLOUGH)
		for j in mini(level, 2) + 1:
			var a := rot + 1.3 + 2.1 * j
			var r := ring + 3.6 + 1.4 * _hash(id, j + 201)
			items.append([chunk, _styled(_item("works/plough_team", c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j, 0), who)])
	# Fish racks by the huts.
	if used & (1 << DRYING):
		var who := pl.practice_style(pid, DRYING)
		for j in 1 + mini(level, 2):
			var a := rot + 0.9 + 0.8 * j
			var r := ring + 0.4
			var key := "industry/fish_smokehouse" if j == 0 and level >= 2 and g.get("fishing_water", false) and used & (1 << POTTERY) else "works/drying_rack"
			items.append([chunk, _styled(_item(key, c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j, 0), who)])
	# Capabilities You Can See: the crafts' yards at the village's edge. Each yard's fire is
	# the built material's char slot, which glows at night where people live.
	var crafts := []
	if used & (1 << POTTERY):
		crafts.append([POTTERY, "workshop/kiln"])
	if used & (1 << IRON):
		crafts.append([IRON, "workshop/bloomery"])
	if used & ((1 << COPPER) | (1 << BRONZE)):
		crafts.append([BRONZE if used & (1 << BRONZE) else COPPER, "workshop/smithy"])
	if used & (1 << WEAVING):
		crafts.append([WEAVING, "workshop/loom"])
	for j in crafts.size():
		var a := rot + 2.35 + 0.62 * j
		var r := ring + 1.0 + 0.5 * _hash(id, j + 311)
		var who := pl.practice_style(pid, int(crafts[j][0]))
		items.append([chunk, _styled(_item(String(crafts[j][1]), c, f, cos(a) * r, sin(a) * r, unit * 0.8, a + PI * 0.5,
				cell, biome, id + 300 + j, INHABITED), who)])
	# Stores kept against the lean years: a row of raised stores, or clay ones where timber is short.
	if used & (1 << GRANARIES):
		var store := "seats/clay_store" if stone & (1 << GRANARIES) else "seats/raised_store"
		var who := pl.practice_style(pid, GRANARIES)
		for j in 1 + level:
			var a := rot + PI - 0.55 - 0.42 * j
			var r := ring + 0.45
			items.append([chunk, _styled(_item(store, c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j, 0), who)])
	# What they believe, set up where all can see it, beside the huts.
	const SHRINES := ["shrines/river_posts", "shrines/ancestor_stones", "shrines/feast_ground", "shrines/war_poles"]
	for b in SHRINES.size():
		if beliefs & (1 << b):
			# Faith hook: a people's faith markers (a shrine form, a trim motif) go here, read through
			# pl.faith(pid) (PeopleLook.faith; always -1 in "Peoples You Can Tell Apart"). Nothing is drawn for it yet.
			var a := rot + 0.35 + 1.55 * b
			var r := ring * 0.55 + 0.4
			var shrine: String = "faith/standing_stones" if b == 1 else SHRINES[b]
			items.append([chunk, _item(shrine, c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + b, 0)])
	# How they decide: the elders' ring in each village of some size (a chief's seat has its hall).
	if int(g.get("polity", 0)) == 1 and level >= 1:
		var a := rot + PI * 0.75
		var r := ring * 0.5
		items.append([chunk, _item("seats/council_ring", c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id, 0)])


# Built From Every Age: the structures a place sets up beyond its homes (signature_purposes), each the
# work of its age in a tradition its land calls for (StructureCatalogue.pick), round the place at `r0`
# (layout units) plus half the structure's own width, facing it. A people's places choose alike (the
# draw is the people's hash), so peoples on the same land differ and a people's own villages agree.
# Landmarks wait for a village of some size; a purpose with nothing of its age falls back at most one
# age. Each turns aside from a town's quarters and the structures before it (_clear_spot), then yields
# to the homes and civic buildings in the clearance pass (_on_land).
const SIGNATURE_GAP := 2.6          # past the ring of homes: beyond the pens (ring + 1.95 + 0.55 k)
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


func _early(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, f: Array, unit: float, biome: int, rot: float) -> void:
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
		var destination := CAMP_STORE if to_store and home == Home.CAMP else 0.0
		if to_store and home == Home.VILLAGE:
			# The first granary of the town layout (_village: ring + 0.95, behind the square).
			var tier := mini(maxi(int(g["level"]), _pop_tier(g)), 3)
			destination = -(1.55 + 0.24 * float([1, 4, 7, 11][tier]) + 0.95)
		var start := destination + 2.8 * metres
		var person := _item("early/" + model, c, f, ca * start, sa * start + 1.3 * metres, unit, rot, cell, biome, id, WALK)
		person.face = _offset(c, f, ca * destination, sa * destination)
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


func _ruin(m: Dictionary, rank: int, items: Array, biomes: PackedByteArray, unit: float, list: Array) -> void:
	if not _ctx.sim.knows_place(m.direction):
		return
	var cell := int(m.get("cell", 0))
	var level := clampi(int(m.get("level", 1)), 0, 3)
	var n := clampi(int(m.get("homes", 3)), 2, RUIN_HOMES_MAX)
	var ring := 1.55 + 0.24 * float([1, 4, 7, 11][level])      # the village's own ring for its size
	var extent := ring * 1.24 + 0.9
	var rot := _hash(cell, 3) * TAU
	var known: Array = _ctx.known
	var placement: Dictionary = _ctx.sim.ruin_placement(m.direction, cell, rank, extent, rot,
		m.get("toward_direction", Vector3.ZERO), _planet_km, PLACE_SCALE, (int(m.get("works", 0)) & WORK_ROAD) != 0,
		RUIN_NEAR_UNITS, RUIN_ROAD_UNITS, known[0], known[1], _ctx.exag)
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
	const COAST_OFFSETS_KM := [0.0, -0.18, 0.18, -0.5, 0.5, -1.0, 1.0]
	var known: Array = _ctx.known
	for key in landings:
		var e: Dictionary = landings[key]
		var g: Dictionary = by_id.get(e.group_id, {})
		var start: Vector3 = _site_of(g) if not g.is_empty() else e.land
		var sea: Vector3 = e.sea
		var across := start.cross(sea).normalized()
		var shore := Vector3.ZERO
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
					shore = bank
				break
			if shore != Vector3.ZERO:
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
			var bkey := odd_boat(harbour_boat("boats/moored", craft, biome, k, _hash(id, k + 307)), _ctx.otherworld, biome,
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
			var bkey := odd_boat(harbour_boat("boats/rowing" if k == 0 else "boats/moored", craft, biome, k + 1, _hash(id, k + 307)),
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
			var deck_end := ramp[0] + quay_pt * (0.65 - 0.14) * unit
			stretches.append([chunk, "town_props/boardwalk", deck_end, ramp[1], unit, 8.0, 0.0, biome, _hash(id, 77), 0.0])
			dock_road = PackedVector3Array([quay_pt, landing])
	if not g.is_empty() and not dock_road.is_empty():
		var site := _site_of(g)
		var dist_km := landing.angle_to(site) * _planet_km
		var known_road := _dry_approach(landing, site, dist_km)
		if not known_road.is_empty():
			dock_road.append_array(known_road.slice(1))
			var road_dirs := known_road
			var steps := road_dirs.size() - 1
			var road_pts: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1], road_dirs, _ctx.exag, true)
			var road_u := SceneryAssets.KM_PER_M / _planet_km
			var s := 0
			var harbour_run := PackedVector3Array()
			while s < steps:
				var from_pt: Vector3 = road_pts[s]
				var to_pt: Vector3 = road_pts[s + 1]
				if s < 2:
					if _road_over_river(_ctx.sim, road_dirs[s], road_dirs[s + 1], 0.0023 / _planet_km):
						var span := _river_span(road_dirs[s], road_dirs[s + 1], 24)
						if span.size() == 2:
							var ends: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1],
								PackedVector3Array([span[0], span[1]]), _ctx.exag, true)
							if ends.size() == 2:
								if ends[0].distance_to(from_pt) > 1e-9:
									stretches.append([chunk, "town_props/boardwalk", from_pt, ends[0], unit * 0.85, 8.0, 0.08, biome, _hash(id * 131 + s, 77), 0.0])
								stretches.append([chunk, "ways/bridge", ends[0], ends[1], road_u, 14.0, 0.95, biome, _hash(id * 131 + s, 79), 0.0])
								from_pt = ends[1]
					if from_pt.distance_to(to_pt) > 1e-9:
						stretches.append([chunk, "town_props/boardwalk", from_pt, to_pt, unit * 0.85, 8.0, 0.08, biome, _hash(id * 131 + s, 77), 0.0])
				else:
					if _road_over_river(_ctx.sim, road_dirs[s], road_dirs[s + 1], 0.0023 / _planet_km):
						var span := _river_span(road_dirs[s], road_dirs[s + 1], 24)
						if span.size() == 2:
							var ends: PackedVector3Array = _ctx.sim.surface_points(known[0], known[1],
								PackedVector3Array([span[0], span[1]]), _ctx.exag, true)
							if ends.size() == 2:
								if ends[0].distance_to(from_pt) > 1e-9:
									harbour_run.append(road_dirs[s])
									harbour_run.append(span[0])
								if harbour_run.size() >= 2:
									_append_road_ribbon(chunk, harbour_run, 1.6, true, 0.92, true, true)
								harbour_run.clear()
								stretches.append([chunk, "ways/bridge", ends[0], ends[1], road_u, 14.0, 0.95, biome, _hash(id * 131 + s, 79), 0.0])
								harbour_run.append(span[1])
								s += 1
								continue
					if harbour_run.is_empty():
						harbour_run.append(road_dirs[s])
					harbour_run.append(road_dirs[s + 1])
				s += 1
			if harbour_run.size() >= 2:
				_append_road_ribbon(chunk, harbour_run, 1.6, true, 0.92, true, true)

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


# Fit the actual oriented base, including its corners and edge midpoints.
# Large slopes reject rigid land props rather than floating or burying them.
func _on_land(items: Array, slot: String) -> Array:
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
			continue
		var grade_lim := PLINTH_MAX_GRADE if levelled else MAX_GRADE
		if not tree and hi - lo > grade_lim * Vector2(model.size.x, model.size.z).length() * it.scale:
			continue
		if not tree and not levelled and hi - lo > RIGID_RELIEF * model.size.y * it.scale:
			continue
		var basis: Basis = candidate[2]
		it.plinth = 0.0
		if tree:
			# A tree stands on its trunk, as SceneryView seats it: the origin at the ground under it,
			# sunk by TREE_SINK_M. Its roots (and a lower LOD's) reach below the origin to be buried,
			# so seating its lowest point on the ground would hold the trunk in the air.
			it.trim_height = -TREE_SINK_M * it.scale
		elif _feet.has(it.key):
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
		var xf := Transform3D(basis, base + it.dir * (it.trim_height + it.lift_m * it.scale))
		var bounds := xf * model
		if it.row:
			# A world box round a turned house on a sphere is far wider than the house; its row's spacing
			# keeps it off its neighbours, so it claims only its middle and still yields to everything else.
			bounds = AABB(bounds.get_center() - bounds.size * ROW_CLAIM * 0.5, bounds.size * ROW_CLAIM)
		if _solids.overlaps(bounds):
			continue
		_solids.add(slot, bounds)
		if not it.key.begins_with("tree_") and it.key != "commons/garden" and it.key != "town_props/fence":
			_structure_solids.add(slot, bounds)
		kept.append(entry)
	return kept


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
	var family := key.get_slice("/", 0)
	# A new residential block must never displace a civic landmark.
	if family in ["hall", "seats"] or key == "commons/hall":
		return -1
	if family.begins_with("tree_"):
		return 4
	if key == "commons/garden":
		return 3
	if family in ["quarters", "commons", "hut", "warehouse", "granary", "dock", "town_house", "workshop", "early", "defences"]:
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
	if not store.has(it.key):
		store[it.key] = PackedFloat32Array()
	var a: PackedFloat32Array = store[it.key]
	a.append_array([basis.x.x, basis.y.x, basis.z.x, o.x,
		basis.x.y, basis.y.y, basis.z.y, o.y,
		basis.x.z, basis.y.z, basis.z.z, o.z,
		float(it.cell), float(it.biome), it.seed, it.flags])
	store[it.key] = a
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
		if not store.has(PLINTH_KEY):
			store[PLINTH_KEY] = PackedFloat32Array()
		var pa: PackedFloat32Array = store[PLINTH_KEY]
		var pb := pxf.basis
		pa.append_array([pb.x.x, pb.y.x, pb.z.x, pxf.origin.x,
			pb.x.y, pb.y.y, pb.z.y, pxf.origin.y,
			pb.x.z, pb.y.z, pb.z.z, pxf.origin.z,
			float(it.cell), float(it.biome), it.seed, 0.0])
		store[PLINTH_KEY] = pa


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
		var bucket: Array = buckets[bk]
		var chunk := _chunk((bucket[0] as Vector3).normalized(), {}, true)
		chunk["bounds"] = (bucket[2] as AABB).grow(2.0 / _planet_km)
		var paved := bool(bucket[3])
		var half_m := 2.4 if paved else 2.0
		for run: PackedVector3Array in bucket[1]:
			_append_road_ribbon(chunk, run, half_m, paved, 0.92, true, true)
		(job[7] as Array).append(chunk)
	return true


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
		opacity: float, cap_start: bool, cap_end: bool) -> void:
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
	var pval := 1.0 if paved else 0.0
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
		var col0 := Color(pval, f0, half_m, opacity)
		var col1 := Color(pval, f1, half_m, opacity)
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
		if "%.1f|%.2f" % [_planet_km, GraphicsQuality.range_scale()] != _ranges_key:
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
	elif moved or (not _layout_due.is_empty() and (paused or now_ms - _ms >= sync_interval_ms)):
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
			_assign_bands(true, big_jump)
			if big_jump:
				# Entering or leaving floating-origin mode shifts u_world_origin across the whole planet;
				# flush all queued MultiMeshes now so none stay stranded at the old origin (cam_d >> lod_far).
				_flush_uploads()
	if not _chunks.is_empty():
		var t0 := Time.get_ticks_usec()
		var now := Time.get_ticks_msec()
		if now - _scan_ms >= 150:
			_scan_ms = now
			_assign_bands(false)
		main._prof("places", t0)
	if not _pending.is_empty() or not _pending_far_roads.is_empty() or not _pending_near_road_buckets.is_empty():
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


func _rebuild_far_roads(arrays: Array) -> void:
	if arrays.is_empty():
		_far_roads.mesh = null
		_far_roads.visible = false
		return
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_far_roads.mesh = mesh
	_far_roads.visible = true


# Keep layout and bounds in memory. Frustum culling, tier hysteresis, bucket grouping,
# and dirty-key signature detection all run in C++ (SimCore.assign_place_bands).
func _assign_bands(force: bool, initial := false) -> void:
	var cam: Camera3D = main.rig.camera
	if cam == null:
		return
	var cp: Vector3 = main.rig.eye()
	var fwd := cam.global_basis.z
	var rs := GraphicsQuality.range_scale()
	var move_thr := maxf(24.0, main.rig.dist * _planet_km * 0.12) * rs
	if not force and _scan_eye != Vector3.ZERO \
			and cp.distance_to(_scan_eye) * _planet_km < move_thr \
			and fwd.dot(_scan_forward) > 0.985:
		return
	var planes: Array[Plane] = main.rig.frustum()
	_scan_eye = cp
	_scan_forward = fwd
	_scan_planes = planes
	var near_road_lim := ROAD_HANDOFF_MAX_KM * rs + 45.0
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
	for ti in n_tiers:
		var spec: Array = tier_vals[ti]
		var d0 := float(spec[0]) * rs
		var d1 := float(spec[1]) * rs
		var b0 := float(spec[2]) * rs
		var b1 := float(spec[3]) * rs
		limits[ti] = d1 + b1 + 45.0
		lod0_in_lim[ti] = (d0 + b0) * NEAR_IN + 35.0
		lod0_out_lim[ti] = (d0 + b0) * NEAR_OUT + 45.0
		lod1_min_lim[ti] = maxf(0.0, d0 - b0 - 45.0)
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


func _tier_max_km(tier: String, rs: float) -> float:
	if tier == "prop_fine":
		return (500.0 + 30.0 + 25.0) * rs
	if tier == "prop_mid":
		return (620.0 + 40.0 + 25.0) * rs
	if tier == "road":
		return (600.0 + 45.0 + 35.0) * rs
	return 1e9


func _tier_visible(mk: String, rs: float) -> bool:
	if not mk.ends_with("LOD1"):
		return true
	var t := _tier_name(mk.substr(0, mk.length() - 5))
	if t == "road":
		return _min_road_d <= _tier_max_km(t, rs)
	if t == "prop_fine" or t == "prop_mid":
		return _min_town_d <= _tier_max_km(t, rs)
	return true


func _update_tier_visibility(rs: float) -> void:
	for t in _tier_lod1_nodes:
		var lim := _tier_max_km(String(t), rs)
		var min_d := _min_road_d if t == "road" else _min_town_d
		var ok := min_d <= lim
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
	var near_done := 0
	while not _pending.is_empty() and String(_pending[0]).ends_with("LOD0"):
		if near_done > 0 and not _initial_upload and Time.get_ticks_usec() - t0 >= UPLOAD_US_INIT:
			break
		var mk_n: String = _pending.pop_front()
		_pending_set.erase(mk_n)
		var kn := mk_n.substr(0, mk_n.length() - 5)
		if _fill(mk_n, _near_by_key.get(kn, empty_idx), rs):
			did_near = true
			near_done += 1
	if not _pending_far_roads.is_empty():
		var far_arr := _pending_far_roads
		_pending_far_roads = []
		_rebuild_far_roads(far_arr)
		if not _initial_upload:
			main._prof("places_upload", t0)
			return
	var road_done := 0
	while not _pending_near_road_buckets.is_empty():
		var entry: Array = _pending_near_road_buckets.pop_front()
		_rebuild_near_road_bucket(int(entry[0]), entry[1], String(entry[2]))
		road_done += 1
		if not _initial_upload and (road_done >= 4 or Time.get_ticks_usec() - t0 >= UPLOAD_US):
			main._prof("places_upload", t0)
			return
	var budget := UPLOAD_US_INIT if _initial_upload else UPLOAD_US
	var max_items := 999 if _initial_upload else (0 if did_near else 12)
	var uploaded := 0
	while not _pending.is_empty() and uploaded < max_items and (uploaded == 0 or Time.get_ticks_usec() - t0 < budget):
		var mk: String = _pending.pop_front()
		_pending_set.erase(mk)
		var k := mk.substr(0, mk.length() - 5)
		var by: Dictionary = _near_by_key if mk.ends_with("LOD0") else _by_key
		if _fill(mk, by.get(k, empty_idx), rs):
			uploaded += 1
	if _pending.is_empty():
		_initial_upload = false
	main._prof("places_upload", t0)


func _flush_uploads() -> void:
	var rs := GraphicsQuality.range_scale()
	var empty_idx := PackedInt32Array()
	if not _pending_far_roads.is_empty():
		var far_arr := _pending_far_roads
		_pending_far_roads = []
		_rebuild_far_roads(far_arr)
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
	var rs := GraphicsQuality.range_scale()
	_ranges_key = "%.1f|%.2f" % [_planet_km, rs]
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
		var building := item_key.begins_with("tree_") or item_key.get_slice("/", 0) in ["quarters", "commons", "hall", "hut", "seats", "town_house", "granary", "warehouse"]
		var detailed := lod0 and building and GraphicsQuality.level() == GraphicsQuality.HIGH
		if detailed:
			_shadow_lod0_nodes.append(inst)
		inst.lod_bias = 4.0 if detailed else 1.0
		if lod0 and not detailed and GraphicsQuality.level() == GraphicsQuality.HIGH \
				and _tier_name(item_key) in ["landmark", "building", "ruin", "prop_mid"]:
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
