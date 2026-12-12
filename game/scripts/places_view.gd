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
# - Fields only around farming villages, ripening with the society's own
#   season (green, ripe, then stubble and stooks in the lean season), and
#   thin where the crop is poor (texture G).
# - A harbour with open sea trade has boats moored at its jetty, rocking,
#   with goods on the quay; a harbour without (idle, or its crossing closed
#   by storms) has its boats drawn up on the shore, still.
# - Open land routes are laid as roads: a track, or paved where the route
#   carries much, each way once however many routes share it (the coloured
#   line and its moving goods stay the trade's own mark; the road says only
#   that the way is used).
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
	"landmark":      [115.0, 680.0, 18.0, 80.0, 90.0],
	"building":      [105.0, 580.0, 16.0, 75.0, 85.0],
	"ruin":          [110.0, 680.0, 18.0, 80.0, 90.0],
	"field":         [115.0, 520.0, 18.0, 70.0, 80.0],
	"road":          [ 80.0, 275.0, 14.0, 45.0, 45.0],
	"boats_harbour": [120.0, 760.0, 18.0, 90.0, 90.0],
	"prop_mid":      [ 85.0, 270.0, 14.0, 40.0, 45.0],
	"prop_fine":     [ 70.0, 185.0, 12.0, 30.0, 35.0],
}
const NEAR_EDGE_KM := 115.0
const ROAD_EDGE_KM := 85.0
const NEAR_IN := 1.32               # a chunk joins the near buffers inside this many times its LOD0 distance
const NEAR_OUT := 1.55              # and leaves them beyond this
const ROAD_HANDOFF_MIN_KM := 195.0
const ROAD_HANDOFF_MAX_KM := 290.0
const UPLOAD_US := 250              # live LOD0 buffer upload budget a frame (µs)
const UPLOAD_US_INIT := 1500        # initial load buffer upload budget (µs)
const ROAD_STEP_KM := 1.2           # one road model (10 m at the diorama scale)
const ROAD_CHUNK_KM := 40.0         # roads are grouped in chunks of about this size
const PAVED_TRAFFIC := 300.0        # a route carrying this much a year is paved
const SYNC_S := 1.5                 # while time runs, the layout follows the snapshot at most this often
const WORK_US := 1000               # layout work a frame while time runs (µs)
const WORK_US_PAUSED := 12000       # and once it has been stopped for PAUSED_MS
const PAUSED_MS := 1000             # (the core stops for a frame at some events)
# The places draw larger than the scenery's diorama scale, layout and models
# alike, so a village reads among the trees from the regional view.
const PLACE_SCALE := 2.4
const DRY_MIN_M := 1.5              # land is where the drawn ground stands this far above the sea

const INHABITED := 1
const LEAN := 2
const HUNGRY := 4
const BURNED := 8
const ABANDONED := 16
const BOB := 64
const SWAY := 128
const GROWING := 512                # a field's standing crop (shown while the season grows it)
const HARVEST := 1024               # its stubble and stooks (shown in the lean season)
const FOOD := 2048                  # a village building: its food outlook is read from village_food by its group id (the seed's integer part)
const LANTERN := 4096               # ambient street / quay lantern glow
const STYLED := 262144              # the seed's integer part is a people id: the shader gives the item that people's colours (kinds 1 and 3)
const PEOPLE_ID_MOD := 1024         # (people ids wrap here, as people_look.gd's texture does)
const FOOD_W := 256                 # village_food is FOOD_W x FOOD_W, one texel a group id
const HEARTH := 16384             # the opening's hearths (kind 6 only); its own bit, not LANTERN's
const WALK := 8192                 # the opening's provisioning trips (kind 6 only)
const CAMP_STORE := 6.2 * SceneryAssets.KM_PER_M

enum Home { LEGACY, BAND, CAMP, VILLAGE }
enum Provision { NONE, GATHERED, FISHED, HERDED, STORED, RECOVERED }
const GOOD_IMPORT_KEYS := {3: "cargo/salt_import", 4: "cargo/timber_import", 5: "cargo/fiber_import"}
const GOOD_LOCAL_KEYS := {0: "cargo/grain_local", 2: "cargo/fish_local", 4: "cargo/timber_local"}

const HUTS := [1, 3, 6, 10]
const FIELDS := [3, 5, 8, 12]

var main: Node
var view: Node                      # the society view
var _mmi := {}                      # "<family>/<variant>/<LOD>" -> MultiMeshInstance3D
var _chunks: Array = []             # [{centre: Vector3, items: {"family/variant": PackedFloat32Array}, road: bool}]
var _key := ""
var _ms := 0
var _near := {}                     # chunk id -> true: the chunks in the near (LOD0) buffers
var _mid := {}                      # chunk ids in the padded view for LOD1
var _by_key := {}                   # "family/variant" -> the visible chunks that hold it (LOD1)
var _near_by_key := {}              # and the near chunks that hold it (for LOD0 buffers)
var _pending: Array = []            # mesh keys still to upload after a layout
var _model_bounds := {}             # base model key -> bounds shared by both levels of detail
var _tier_lod1_nodes := {}          # "prop_fine" | "prop_mid" | "road" -> Array[MultiMeshInstance3D]
var _initial_upload := false
var _min_town_d := 0.0
var _min_road_d := 0.0
var _biomes := PackedByteArray()    # texture B, fetched again when the ground changes
var _biomes_geo := ""
var _site_cache := {}
var _solids: AssetClearance
var clearance_serial := 0
var solid_clearance: AssetClearance
var road_clearance: AssetClearance
var _road_solids: AssetClearance
var _solid_dirty := false
var _ranges_key := ""
var _scan_ms := 0
var _paused_ms := -1                # when time stopped (msec), or -1 while it runs
var _planet_km := 6371.0
var _road_cache := {}               # edge key -> PackedVector3Array (its placed sub-points)
var _road_geo := ""
var _far_road_edges: Array = []     # [[ek, paved], ...] from latest finished _roads_part
var _far_roads_dirty := false
var _far_roads: MeshInstance3D
var _far_road_mat: ShaderMaterial
var _slots := {}                    # slot (a village, a road, the harbours, the marks) -> {sig, chunks}
var _jobs: Array = []               # slots to lay out again: [slot, sig, kind, data, distance, ...]
var _ctx := {}                      # the snapshot's pieces the jobs use
var _chunks_dirty := false
var _serial := 0
var _mk_sig := {}                   # mesh key -> the chunks its buffer holds
var enabled := true
var instances_drawn := 0
var ruin_sites := {}                # ruin_key -> where its models stand (beside a living place, not under it), for the pointer
var ruin_serial := 0                # changes whenever ruin_sites does
var harbours := {}                  # group id -> "busy" | "idle" (for captures and checks)
var _seen_version := -1
var _due := {}                      # the latest snapshot, checked on the frame after it arrived
var _due_frame := 0
var _layout_due := {}               # a snapshot to lay out, on the frame after it was checked
var _layout_frame := 0
var _food_img: Image
var _food_tex: ImageTexture
var _food_key := ""
var _sites_changed := false         # a village moved off the water: the pointer's places follow
var town_activity := {}             # group id -> authoritative TownFlow dictionary from SimCore
var _activity_key := -1
var _village_layouts := {}          # group id -> village layout anchor dictionary
var _harbour_layouts := {}          # group id -> harbour layout anchor dictionary
var town_layouts := {}              # merged group id -> complete town + port layout for TownActivityView
var layouts_serial := 0


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "Places"
	SceneryAssets.load_all()
	var built := SceneryAssets.material(main, 1)
	_food_img = Image.create(FOOD_W, FOOD_W, false, Image.FORMAT_R8)
	_food_tex = ImageTexture.create_from_image(_food_img)
	built.set_shader_parameter("village_food", _food_tex)
	var fields := SceneryAssets.material(main, 2)
	var stone := SceneryAssets.material(main, 3)
	# Peoples You Can Tell Apart: each people's colours (view.people_look keeps the textures up to date).
	for m in [built, stone]:
		m.set_shader_parameter("village_people", view.people_look.village_people)
		m.set_shader_parameter("people_look", view.people_look.people_look)
	var moored := SceneryAssets.material(main, 4)
	for key in SceneryAssets.keys():
		var fam: String = key.get_slice("/", 0)
		if key.ends_with("CARD") or fam.begins_with("tree_") or fam == "boulders":
			continue
		var mat: ShaderMaterial = stone
		if fam in ["hut", "hall", "granary", "warehouse", "town_house", "quarters", "commons", "workshop", "seats"]:
			mat = built
		elif fam == "crop_field":
			mat = fields
		elif fam == "boats":
			mat = moored
		elif fam == "early":
			mat = SceneryAssets.material(main, 6)
		_make(key, mat)
	_far_road_mat = ShaderMaterial.new()
	_far_road_mat.shader = load("res://assets/shaders/far_road.gdshader")
	_far_roads = MeshInstance3D.new()
	_far_roads.name = "FarRoads"
	_far_roads.material_override = _far_road_mat
	_far_roads.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_far_roads.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	_far_roads.visible = false
	add_child(_far_roads)
	_set_ranges()


func _make(key: String, mat: ShaderMaterial) -> void:
	var inst := MultiMeshInstance3D.new()
	inst.name = key.replace("/", "_")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = false
	mm.use_custom_data = true
	mm.mesh = SceneryAssets.mesh(key)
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
	if key.ends_with("LOD1"):
		var t := _tier_name(key.substr(0, key.length() - 5))
		if t in ["prop_fine", "prop_mid", "road"]:
			if not _tier_lod1_nodes.has(t):
				_tier_lod1_nodes[t] = []
			(_tier_lod1_nodes[t] as Array).append(inst)


static func _tier_name(item_key: String) -> String:
	var fam := item_key.get_slice("/", 0)
	if fam in ["seats", "hall", "defences", "works", "shrines", "walls", "early"]:
		return "landmark"
	if fam == "dock":
		return "prop_mid" if item_key.begins_with("dock/crane") else "landmark"
	if item_key == "commons/hall":
		return "landmark"
	if fam in ["hut", "quarters", "commons", "town_house", "granary", "warehouse"]:
		return "building"
	if fam in ["ruins", "abandoned"]:
		return "ruin"
	if fam in ["crop_field", "livestock_pen"]:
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


func clear() -> void:
	_chunks.clear()
	_slots.clear()
	_jobs.clear()
	_key = ""
	_due = {}
	_layout_due = {}
	_near.clear()
	_mid.clear()
	_by_key.clear()
	_near_by_key.clear()
	_pending.clear()
	_initial_upload = false
	_biomes_geo = ""
	_road_cache.clear()
	_far_road_edges.clear()
	_far_roads_dirty = false
	if _far_roads != null:
		_far_roads.mesh = null
		_far_roads.visible = false
	_mk_sig.clear()
	_food_key = ""
	harbours.clear()
	ruin_sites.clear()
	ruin_serial += 1
	_site_cache.clear()
	_solids = null
	_road_solids = null
	road_clearance = null
	solid_clearance = null
	_solid_dirty = false
	clearance_serial += 1
	view.village_sites.clear()
	town_activity.clear()
	_activity_key = -1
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
	_key = ""


func active() -> bool:
	return enabled and main.region_view.active


# --- Layout (with the snapshot) -------------------------------------------------------

# Takes the snapshot; the work runs on the frames after it (_process), since
# the frame a snapshot arrives on is already the heaviest of all.
func sync(state: Dictionary) -> void:
	if not active():
		if _chunks.size() > 0:
			clear()
		_due = {}
		_layout_due = {}
		return
	_due = state
	_due_frame = Engine.get_process_frames()


# The frame after a snapshot: the food outlook, and whether the layout must change.
func _check(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var groups: Array = so.get("groups", [])
	_sync_food(groups)
	if _key != "" and not state.get("paused", false) and Time.get_ticks_msec() - _ms < SYNC_S * 1000.0:
		return
	var ak := int(so.get("town_activity_key", 0))
	if ak != _activity_key or town_activity.is_empty():
		town_activity = main.sim.get_town_activity()
		_activity_key = ak
	# What the layout depends on (the season is the shader's: the fields show it).
	var key := PackedStringArray([_geo(so), str(so.get("marks", []).size()), str(int(float(state.get("era_years", 0.0)) / 2.0))])
	# The open ways (a pair of villages along one way; the layout is made from the pairs).
	var pairs: Dictionary = view.trade.pairs_cache
	for k in pairs:
		if pairs[k]["open"]:
			key.append(k)
	for g in groups:
		key.append(_village_sig(g, town_activity.get(int(g["id"]), {})))
	var k := "|".join(key)
	if k == _key:
		return
	_key = k
	_ms = Time.get_ticks_msec()
	_planet_km = state.get("params", {}).get("radius_km", 6371.0)
	var rk := "%.1f|%.2f" % [_planet_km, GraphicsQuality.range_scale()]
	if rk != _ranges_key:
		_set_ranges()
	# The plan itself on the next frame again.
	_layout_due = state
	_layout_frame = Engine.get_process_frames()


# Each village's food outlook for the shader: 0 enough, 1 lean, 2 hungry (by group id).
func _sync_food(groups: Array) -> void:
	var outlook := PackedInt32Array()
	for g in groups:
		var fl := _state_flags(g)
		outlook.append(int(g["id"]) * 4 + (2 if fl & HUNGRY else (1 if fl & LEAN else 0)))
	var k := str(hash(outlook))
	if k == _food_key:
		return
	_food_key = k
	_food_img.fill(Color(0, 0, 0))
	for v in outlook:
		var id := (v >> 2) % (FOOD_W * FOOD_W)
		_food_img.set_pixel(id % FOOD_W, id / FOOD_W, Color((v & 3) / 3.0, 0, 0))
	_food_tex.update(_food_img)


func _geo(so: Dictionary) -> String:
	return "%s|%.1f|%.3f|%d|%d" % [str(main.region_view.center), main.region_view.radius_km, main.globe.exaggeration_now,
		int(so.get("land_serial", 0)), view.river_mask.serial]


static func _pop_tier(g: Dictionary) -> int:
	var pop := float(g.get("population", 50.0))
	return 3 if pop >= 900.0 else (2 if pop >= 380.0 else (1 if pop >= 160.0 else 0))


# Population grows the built-up footprint beyond the base homes for each tier.
static func residential_count(g: Dictionary) -> int:
	var tier := maxi(clampi(int(g.get("level", 2)), 0, 3), _pop_tier(g))
	var population := maxf(float(g.get("population", 50.0)), 950.0)
	var extra := mini(15, floori(log(population / 950.0) * 5.5))
	return maxi(1, [1, 4, 7, 11][tier] + extra - int(g.get("way", 0) == 0))


# Build up the inner streets first. Use the same population buckets as
# residential_count and _village_sig so growth and depopulation update together.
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


static func _good_bucket(v: float) -> int:
	return 0 if v < 4.0 else (1 if v < 25.0 else (2 if v < 120.0 else 3))


static func _sum_arr(arr: Variant) -> float:
	var total := 0.0
	if arr is PackedFloat64Array or arr is Array:
		for x in arr:
			total += float(x)
	return total


# What a village's models depend on: its place, level, way of life, stores,
# its home (the opening's band, camp or village: stage, hearth, shelter, provisioning and cache,
# which change rarely), what its culture puts on the ground (_culture_sig), and stable
# TownFlow flags/threshold bits (no fine seasonal churn across 192 villages).
func _village_sig(g: Dictionary, act: Dictionary = {}) -> String:
	var s := "%d:%d:%d:%d:%d:%d:%d" % [int(g["id"]), int(g.get("level", 2)), _pop_tier(g), int(g.get("way", 0)),
		int(g["cell"]), int(g.get("above_flood", false)), int(float(g.get("stores_years", 1.0)) < 0.08)]
	if g.has("home"):
		s += ":%d:%d:%d:%d:%d" % [int(g["home"]), int(g["hearth"]), int(g["insulated"]),
			int(g["provision"]), int(g["cache_cell"])]
	s += ":%d:%d" % [_culture_sig(g), residential_count(g)]
	s += _style_sig(g)
	if act.is_empty():
		return s
	var stock: PackedFloat64Array = act.get("stock", PackedFloat64Array())
	var imp: PackedFloat64Array = act.get("imported_stock", PackedFloat64Array())
	var bits := 0
	var bidx := 0
	for gk in [3, 5, 4]:
		if gk < stock.size() and stock[gk] >= 12.0:
			bits |= 1 << bidx
		if gk < imp.size() and imp[gk] > 3.0:
			bits |= 1 << (bidx + 3)
		bidx += 1
	bidx = 6
	var spec := int(act.get("specialty", -1))
	for gk in [4, 5, 3]:
		if spec == gk:
			bits |= 1 << bidx
		bidx += 1
	if stock.size() > 0 and stock[0] > 16.0:
		bits |= 1 << 9
	if stock.size() > 2 and stock[2] > 5.0:
		bits |= 1 << 10
	return "%s:%d:%d:%d:%d:%d:%d" % [s, int(act.get("sea_closed_by_storm", false)),
		int(act.get("local_work_shift", false)), int(act.get("storm_blocked_goods", 0)),
		int(act.get("storm_draw_goods", 0)), int(act.get("local_shift_goods", 0)), bits]


# Peoples You Can Tell Apart: what a village's people puts into the layout: its roof form and wall
# material (they choose models) and, for each practice it uses, the people whose style the works
# show (baked into the items' seeds). Colours are not here: they go by texture, with no new layout.
func _style_sig(g: Dictionary) -> String:
	var pl: PeopleLook = view.people_look
	var pid := int(g.get("people", -1))
	var s := ":p%d.%d" % [pid, pl.style_key(pid)]
	var used := int(g.get("practices", 0))
	for p in PeopleLook.PRACTICES:
		if used & (1 << p):
			s += ".%d" % pl.practice_style(pid, p)
	return s


# Knowledge travels: what the village's culture puts on the ground (_culture).
static func _culture_sig(g: Dictionary) -> int:
	return int(g.get("practices", 0)) | int(g.get("stone", 0)) << 5 | int(g.get("beliefs", 0)) << 10 \
		| int(g.get("polity", 0)) << 14 | int(g.get("seat", false)) << 16


static func _state_flags(g: Dictionary) -> int:
	var f := INHABITED
	if float(g.get("hunger", 0.0)) > 0.1:
		f |= HUNGRY
	elif float(g.get("food_year", 1.0)) < 0.95:
		f |= LEAN
	return f


static func _hash(a: int, b: int) -> float:
	var h := (a * 73856093) ^ (b * 19349663) ^ 0x5bd1e995
	h = (h ^ (h >> 13)) * 1274126177
	h = h ^ (h >> 16)
	return float(h & 0xFFFF) / 65535.0


# One item to place: where (a direction), its model, its scale and facing, and what it shows.
class Item:
	var key: String
	var dir: Vector3
	var scale: float
	var face: Vector3     # a direction it faces (its door, its bow), or ZERO for its yaw
	var yaw: float
	var cell: int
	var biome: int
	var seed: float
	var flags: float
	var lift_m := 0.0     # model metres up (boats on the water, posts in it)
	var trim_height := 0.0  # world-space adjustment after fitting the base
	var tilt := 0.0       # radians about its length (boats drawn up on a shore)


# Plans the layout: each village, the harbours and raided
# villages, and each road is a slot with a signature of what it depends on.
# A slot whose signature changed is laid out again by a job; the jobs run a
# few milliseconds a frame (_work), and until a slot's job has run its old
# models stand.
func _layout(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var now: float = state.get("era_years", 0.0)
	var geo := _geo(so)
	var ak := int(so.get("town_activity_key", 0))
	if ak != _activity_key or town_activity.is_empty():
		town_activity = main.sim.get_town_activity()
		_activity_key = ak
	var pairs: Dictionary = view.trade.pairs_cache
	var want := {}                  # slot -> [signature, kind, data, centre]
	for g in so.get("groups", []):
		var id := int(g["id"])
		var c := SocietyView.village_direction(g).normalized()
		want["g%d" % id] = ["%s|%s" % [geo, _village_sig(g, town_activity.get(id, {}))], "village", g, c]
		if g.has("cache_direction"):
			var cache: Vector3 = g["cache_direction"]
			want["cache%d" % id] = ["%s|%d" % [geo, int(g["cache_cell"])], "cache", g, cache]
	# Harbours with the sea routes, open or closed; the marks with their age.
	var sea := PackedStringArray()
	var land := PackedStringArray()     # all open routes' dry edges: inland & sea-approach roads
	for k in pairs:
		var p: Dictionary = pairs[k]
		if p["sea"]:
			sea.append("%s:%d" % [k, int(p["open"])])
		if p["open"] and (p["path"] as PackedVector3Array).size() >= 2:
			land.append("%s:%d:%d" % [k, int(p["sig"]), int(float(p["traffic"]) >= PAVED_TRAFFIC)])
	sea.sort()
	land.sort()
	want["roads"] = ["%s|%s" % [geo, ",".join(land)], "roads", null, main.region_view.target]
	want["harbours"] = ["%s|%s" % [geo, ",".join(sea)], "harbours", null, main.region_view.target]
	_want_ruins(want, so, geo)
	for slot in _slots.keys():
		if not want.has(slot):
			if (slot as String).begins_with("g"):
				var gid := int((slot as String).substr(1))
				_village_layouts.erase(gid)
				_site_cache.erase(gid)
			_slots.erase(slot)
			if _solids != null:
				_solids.remove(slot)
				_solid_dirty = true
			_chunks_dirty = true
	_jobs.clear()
	var target: Vector3 = main.region_view.target
	for slot in want:
		var w: Array = want[slot]
		if not _slots.has(slot) or _slots[slot]["sig"] != w[0]:
			_jobs.append([slot, w[0], w[1], w[2], target.distance_to(w[3])])
	_jobs.sort_custom(func(a, b):
		# Completed building footprints guide the ruins beside them and the road placement.
		var ra := _job_rank(String(a[2]))
		var rb := _job_rank(String(b[2]))
		if ra != rb:
			return ra < rb
		return a[4] < b[4])
	if _jobs.is_empty() and not _chunks_dirty:
		return
	if geo != _biomes_geo:
		_site_cache.clear()
		_biomes_geo = geo
		_biomes = main.sim.get_texture_b()
	_ctx = {"so": so, "now": now, "unit": SceneryAssets.KM_PER_M * PLACE_SCALE / _planet_km,
		"biomes": _biomes, "pairs": pairs, "activity": town_activity}
	# The jobs run from the next frame (_process).


# Runs layout jobs for a few milliseconds (more while time is stopped, so a
# paused view is complete within a few frames).
func _work() -> void:
	var t0 := Time.get_ticks_usec()
	var stopped := _paused_ms >= 0 and Time.get_ticks_msec() - _paused_ms >= PAUSED_MS
	var budget := WORK_US_PAUSED if stopped else WORK_US
	var ran := false
	while not _jobs.is_empty() and Time.get_ticks_usec() - t0 < budget:
		var j: Array = _jobs[0]
		# A village or a ruin takes a fraction of the budget; the other jobs take one or a few
		# milliseconds, so they start only at the top of a frame.
		if ran and not String(j[2]) in ["village", "ruin"]:
			break
		var slot: String = j[0]
		if _solids == null:
			_solids = AssetClearance.new(6.0 / _planet_km)
		if j[2] != "roads":
			_solids.remove(slot)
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
					var h: PackedFloat32Array = main.sim.map_samples(PackedVector3Array([c])).get("height_m", PackedFloat32Array())
					if h.size() > 0:
						h_here = h[0]
				var chunk := _chunk(c, {}, false)
				var gid := int(g["id"])
				var vlayout := _village(items, chunk, g, c, h_here, unit, biomes, _ctx.get("activity", {}).get(gid, {}))
				items = _on_land(items, slot)
				if vlayout.is_empty():
					_village_layouts.erase(gid)  # a band or camp: no town for the activity layer
				else:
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
				harbours.clear()
				_harbour_layouts.clear()
				_harbours(_ctx["pairs"], items, stretches, biomes, unit, list)
				var split := _filter_harbour_items(items, slot)
				items = split[0]
				_place(split[1])
			"ruin":
				_ruin(j[3][0], j[3][1], items, biomes, unit, list)
				items = _on_land(items, slot)
			"roads":
				# The roads are laid in pieces across frames.
				if not _roads_part(j, t0, budget):
					break
				list = j[7]
		_jobs.pop_front()
		ran = true
		_place(items)
		_place_stretches(stretches)
		if _sites_changed:
			_sites_changed = false
			view.refresh_settlements()
		_slots[j[0]] = {"sig": j[1], "chunks": list}
		_chunks_dirty = true
	# The buffers are rebuilt once the jobs are done, on a frame of its own (until
	# then the old models stand).
	if _chunks_dirty and _jobs.is_empty() and not ran:
		_chunks_dirty = false
		var all: Array = []
		for slot in _slots:
			all.append_array(_slots[slot]["chunks"])
		_chunks = all
		if _solid_dirty:
			solid_clearance = _solids.snapshot() if _solids != null else null
			clearance_serial += 1
			_solid_dirty = false
		_rebuild_town_layouts()
		if _far_roads_dirty:
			_far_roads_dirty = false
			_rebuild_far_roads()
		_assign_bands(true)
	main._prof("places_work", t0)


# A chunk: what it holds, where (its distance picks its band), and a serial that names it.
func _chunk(centre: Vector3, items: Dictionary, road: bool) -> Dictionary:
	_serial += 1
	return {"centre": centre, "items": items, "road": road, "id": _serial, "bounds": AABB(centre, Vector3.ZERO)}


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
	var known: Array = view._known()
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, main.globe.exaggeration_now, true)
	var fixed := AssetClearance.new(4.0 / _planet_km)
	var loose := AssetClearance.new(4.0 / _planet_km)
	var kept: Array = []
	for i in mini(points.size(), water_items.size()):
		var entry: Array = water_items[i]
		var it: Item = entry[1]
		var model: AABB = _model_bounds.get(it.key, AABB())
		var xf := Transform3D(_item_basis(it), points[i] + it.dir * it.lift_m * it.scale)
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
	return [land, kept]


func _rebuild_town_layouts() -> void:
	town_layouts.clear()
	for gid in _village_layouts:
		var merged := (_village_layouts[gid] as Dictionary).duplicate(true)
		if _harbour_layouts.has(gid):
			var hl: Dictionary = _harbour_layouts[gid]
			for k in hl:
				merged[k] = hl[k]
		town_layouts[gid] = merged
	for gid in _harbour_layouts:
		if not town_layouts.has(gid):
			town_layouts[gid] = (_harbour_layouts[gid] as Dictionary).duplicate(true)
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


# A village's models: square, storehouse, active stockpiles, workshops, homes, pens and fields.
func _village(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, h_here: float, unit: float,
		biomes: PackedByteArray, act: Dictionary) -> Dictionary:
	var f := RegionView.frame_at(c)
	var id := int(g["id"])
	var cell := int(g["cell"])
	var biome := SceneryView._biome(biomes, cell)
	if biome < 0:
		biome = 8
	var level := clampi(int(g.get("level", 2)), 0, 3)
	var population_tier := _pop_tier(g)
	var home_tier := maxi(level, population_tier)
	var pop := float(g.get("population", 50.0))
	var way := int(g.get("way", 0))
	var empty := float(g.get("stores_years", 1.0)) < 0.08
	var rot := _hash(id, 1) * TAU
	var home: int = g.get("home", Home.LEGACY)
	var pid := int(g.get("people", -1))   # whose look the buildings take (people_look.gd)
	# Before the first village: a band's or camp's fire is what makes a place lived in.
	var flags := FOOD | (INHABITED if home == Home.LEGACY or g.get("hearth", false) else 0)
	if home != Home.LEGACY:
		_early(items, chunk, g, c, f, unit, biome, rot)
	if home == Home.BAND or home == Home.CAMP:
		return {}  # bands and camps keep their camp art: no square, boardwalk, lanterns or yard
	var ring := 1.55 + 0.24 * float([1, 4, 7, 11][home_tier])
	var layout := {"id": id, "cell": cell, "biome": biome, "site": c, "square_pos": c, "pop": pop,
		"storehouse_pos": c, "workshops": [], "homes": [], "act": act}

	# Town square / civic heart: hall for large centres, cobble boardwalk, well, market, ambient lanterns.
	# Knowledge travels: a chief's seat has the great hall where the village hall would stand (the
	# same 13 x 8 m footprint), and the square, market and storehouse are spaced as for a hall.
	var seat: bool = g.get("seat", false)
	var has_hall := seat or ((level >= 2 or pop >= 400.0) and (home == Home.LEGACY or level == 3))
	if seat:
		items.append([chunk, _styled(_item("seats/chief_hall", c, f, 0.0, 0.0, unit * 1.0, rot, cell, biome, id, INHABITED), pid)])
	elif has_hall:
		items.append([chunk, _fed(_item("commons/hall" if view.people_look.roof_form(pid) == PeopleLook.Roof.GABLE else _form("hall/settled", pid), c, f, 0.0, 0.0, unit * 1.0, rot, cell, biome, id, flags), id)])
	if (seat or has_hall) and SceneryAssets.has("town_props/banner/LOD0"):
		# The people's banner beside its hall or chief's seat (trim and accent colours).
		var bn_xy := Vector2(cos(rot + 1.5), sin(rot + 1.5)) * 0.95
		items.append([chunk, _styled(_item("town_props/banner", c, f, bn_xy.x, bn_xy.y, unit * 1.1, rot, cell, biome, id + 6, 0.0), pid)])
	if home_tier >= 1:
		var bw := _item("town_props/boardwalk", c, f, cos(rot + 0.9) * 0.45, sin(rot + 0.9) * 0.45, unit * 0.9, rot + 0.9, cell, biome, id + 2, 0.0)
		items.append([chunk, bw])
		var well_xy := Vector2(cos(rot + 2.05), sin(rot + 2.05)) * 0.85
		items.append([chunk, _item("town_props/well", c, f, well_xy.x, well_xy.y, unit * 1.15, rot, cell, biome, id + 3, 0.0)])
		layout["square_pos"] = _offset(c, f, well_xy.x * 0.5, well_xy.y * 0.5)
		var mkt_xy := Vector2(cos(rot - 0.85), sin(rot - 0.85)) * (1.68 if has_hall else 1.12)
		var mkt := _fed(_item("commons/market", c, f, mkt_xy.x, mkt_xy.y, unit * 1.13, 0.0, cell, biome, id + 4, flags), id)
		mkt.face = c
		items.append([chunk, mkt])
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
	var base_homes := maxi(1, [1, 4, 7, 11][home_tier] - int(way == 0))
	var n_homes := residential_count(g)
	for k in n_homes:
		var a := rot + TAU * (float(k) + 0.35 * _hash(id, k + 7)) / base_homes
		var r := ring * (0.82 + 0.42 * _hash(id, k + 31)) if home_tier >= 1 else 0.0
		if k >= base_homes:
			var extra := k - base_homes
			var lane := extra % 3
			var row := extra / 3
			a = rot + TAU * float(lane) / 3.0 + (0.11 if row % 2 == 0 else -0.11)
			r = ring + 1.45 + float(row / 2) * 1.12 + 0.25 * _hash(id, k + 31)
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
			elif k % 3 != 2 and view.people_look.roof_form(pid) == PeopleLook.Roof.GABLE:
				vkey = "commons/lodge"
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
	var infill := clampi(n_homes - base_homes, 0, 6)
	for block in infill:
		var a := rot + TAU * (float((block % 2) * 3 + block / 2) + 0.35) / 6.0
		var r := 2.42 + 0.12 * _hash(id, block + 31)
		var row_key := _form("quarters/row", pid)
		var frontage := _fed(_item(row_key, c, f, cos(a) * r, sin(a) * r, unit * 0.74,
			0.0, cell, biome, id * 37 + block, flags), id)
		frontage.face = c
		items.append([chunk, frontage])
		(layout["homes"] as Array).append(frontage.dir)

	# Granaries where they farm; worn when the stores are nearly gone.
	if way == 1 or home == Home.VILLAGE:
		var n_gran: int = [1, 1, 2, 3][level]
		for k in n_gran:
			var a := rot + PI + 0.65 * k
			var r := ring + 0.95
			items.append([chunk, _fed(_item("granary/" + ("worn" if empty else "settled"), c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id + k, flags), id)])
	# Pens where they herd (and one at a farming village of some size).
	var n_pens: int = [1, 2, 3, 4][level] if way == 2 else (1 if home == Home.LEGACY and way == 1 and level >= 2 else 0)
	for k in n_pens:
		var a := rot + 2.2 + 1.0 * k
		var r := ring + 1.95 + 0.55 * k
		items.append([chunk, _item("livestock_pen/" + ("worn" if empty else "settled"), c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id + 7 * k, 0)])
	# Fields around farming villages, by the society's season; walls and terraces between some.
	if way == 1:
		var n_fields: int = FIELDS[level]
		var field_edge := ring + 2.6 + 0.13 * float(n_homes - base_homes)
		var high := h_here > 900.0
		# Peoples You Can Tell Apart: where the village uses the canals its square fields stand on a grid
		# along the canal runs (the first canal's bearing is the grid's axis); where it uses the plough
		# its fields are strips, all of one heading in the village. Otherwise the ring of plots.
		var used := int(g.get("practices", 0))
		var canals := (used & (1 << CANALS)) != 0
		var plough := (used & (1 << PLOUGH)) != 0 and SceneryAssets.has("crop_field/strip_ripe/LOD0")
		var grid_a := rot + 0.4
		var heading := grid_a if canals else _hash(id, 5) * PI
		var grid: Array = []
		if canals:
			var sq := _size_m("crop_field/ripe", Vector3(6.0, 0.0, 6.0))
			grid = _field_grid(n_fields, field_edge, maxf(sq.x, sq.z) * SceneryAssets.KM_PER_M * 0.66, grid_a, ring)
		var strip := _size_m("crop_field/strip_ripe", Vector3(2.0, 0.0, 8.0)) if plough else Vector3.ZERO
		for k in n_fields:
			var a := rot + TAU * (float(k) + 0.5 * _hash(id, k + 71)) / n_fields
			var r := field_edge + 2.2 * _hash(id, k + 91) + 0.9 * (k % 2)
			var fx := cos(a) * r
			var fy := sin(a) * r
			var yaw := a + PI * 0.5
			if canals:
				if k >= grid.size():
					break
				fx = (grid[k] as Vector2).x
				fy = (grid[k] as Vector2).y
				yaw = grid_a
			var fs := unit * 0.6 * lerpf(0.85, 1.1, _hash(id, k + 3))
			var fallow := _hash(id, k + 113) < 0.15
			if plough:
				# Three parallel strips a site, their long axis along the village's heading.
				var long_z := strip.z >= strip.x
				var s_yaw := heading if long_z else heading - PI * 0.5
				var width := minf(strip.x, strip.z) * SceneryAssets.KM_PER_M * 0.6 * 1.05
				for j in 3:
					var sx := fx - sin(heading) * (j - 1) * width
					var sy := fy + cos(heading) * (j - 1) * width
					var sid := id + k * 3 + j
					if fallow:
						items.append([chunk, _item("crop_field/strip_fallow", c, f, sx, sy, fs, s_yaw, cell, biome, sid, 0)])
					else:
						items.append([chunk, _item("crop_field/strip_ripe", c, f, sx, sy, fs, s_yaw, cell, biome, sid, GROWING)])
						items.append([chunk, _item("crop_field/strip_harvested", c, f, sx, sy, fs, s_yaw, cell, biome, sid, HARVEST)])
			elif fallow:
				items.append([chunk, _item("crop_field/fallow", c, f, fx, fy, fs, yaw, cell, biome, id + k, 0)])
			else:
				items.append([chunk, _item("crop_field/ripe", c, f, fx, fy, fs, yaw, cell, biome, id + k, GROWING)])
				items.append([chunk, _item("crop_field/harvested", c, f, fx, fy, fs, yaw, cell, biome, id + k, HARVEST)])
			if level >= 1 and k % 2 == 1 and not canals and not plough:
				var wall := "walls/terrace_step" if high else "walls/field_wall"
				var wr := r + 1.0
				items.append([chunk, _item(wall, c, f, cos(a) * wr, sin(a) * wr, unit, a + PI * 0.5, cell, biome, k, 0)])
		if level >= 2 and (home == Home.LEGACY or level == 3) and not (int(g.get("practices", 0)) & (1 << PALISADES)):
			var ga := rot + PI * 1.5
			items.append([chunk, _item("walls/gate_wall", c, f, cos(ga) * (ring + 1.2), sin(ga) * (ring + 1.2), unit, ga + PI * 0.5, cell, biome, 3, 0)])
	_culture(items, chunk, g, c, f, ring, rot, unit, cell, biome)
	return layout


# Square fields on a grid whose axis is `axis` (the first canal's bearing), `n` of them, the
# nearest the village first, on both sides of it and clear of the other two canals' bearings.
# Positions in layout km (_item's x and y).
static func _field_grid(n: int, start: float, side: float, axis: float, ring: float) -> Array:
	var cells: Array = []
	for i in 4:
		for jv in 4:
			for sgn in [1.0, -1.0]:
				cells.append(Vector2(sgn * (start + (i + 0.5) * side), (jv - 1.5) * side))
	cells.sort_custom(func(p: Vector2, q: Vector2) -> bool: return p.length_squared() < q.length_squared())
	var out: Array = []
	var ca := cos(axis)
	var sa := sin(axis)
	for p in cells:
		var w := Vector2(ca * p.x - sa * p.y, sa * p.x + ca * p.y)
		var bearing := atan2(w.y, w.x)
		if w.length() > ring and (absf(angle_difference(bearing, axis + TAU / 3.0)) < 0.25 or absf(angle_difference(bearing, axis + 2.0 * TAU / 3.0)) < 0.25):
			continue
		out.append(w)
		if out.size() >= n:
			break
	return out


# Knowledge travels: a village shows what its people do, believe and how they
# decide, so the player reads it from the ground (sim/culture.h). Nothing is
# drawn for what a village only knows of: only what it uses.
const GRANARIES := 0
const CANALS := 1
const PLOUGH := 2
const PALISADES := 3
const DRYING := 4
const RUN_M := 8.0                   # one palisade or wall model's length
const HARBOUR_GAP := 0.5             # radians either side of the way to a harbour the palisade leaves open
const HARBOUR_NEAR_KM := 120.0       # a sea route's landing this near a village is its harbour


# The bearings (the ring's angle, as _item's x and y) from a village to the landings of the sea
# routes beside it: where its harbour and the dock road are.
func _harbour_bearings(c: Vector3, f: Array) -> Array:
	var out: Array = []
	var pairs: Dictionary = _ctx.get("pairs", {})
	for k in pairs:
		var p: Dictionary = pairs[k]
		if not p["sea"]:
			continue
		var path: PackedVector3Array = p["path"]
		var wet: PackedByteArray = p["wet"]
		var n := mini(path.size(), wet.size())
		var first := -1
		var last := -1
		for i in n:
			if wet[i] == 1:
				if first < 0:
					first = i
				last = i
		if first < 1 or last + 1 >= n:
			continue
		for land in [path[first - 1], path[last + 1]]:
			var d := (land as Vector3).normalized()
			if d.angle_to(c) * _planet_km > HARBOUR_NEAR_KM:
				continue
			var to := d - c
			var x := to.dot(f[2] as Vector3)
			var y := to.dot(f[1] as Vector3)
			if absf(x) + absf(y) > 0.0:
				out.append(atan2(y, x))
	return out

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
	var pl: PeopleLook = view.people_look
	var pid := int(g.get("people", -1))
	# The palisade (or a drystone wall where timber is short) rings the huts, a gate toward the fields' gap.
	if used & (1 << PALISADES):
		var wall_r := ring + 1.2
		var run_km := RUN_M * SceneryAssets.KM_PER_M
		var n := maxi(6, ceili(TAU * wall_r / run_km))
		var ga := rot + PI * 1.5
		var kind := "defences/stone_wall" if stone & (1 << PALISADES) else "defences/palisade"
		# A people that builds in mudbrick raises an earth wall where the village's is of stone.
		if kind == "defences/stone_wall" and pl.wall_kind(pid) == PeopleLook.Wall.MUDBRICK and SceneryAssets.has("defences/earth_wall/LOD0"):
			kind = "defences/earth_wall"
		var who := pl.practice_style(pid, PALISADES)
		var s := TAU * wall_r / (float(n) * run_km)  # stretch the runs to close the ring
		var gaps := _harbour_bearings(c, f)  # A Living Town: the dock road and boardwalk stay open
		for k in n:
			var a := ga + TAU * float(k) / n
			if gaps.any(func(b: float) -> bool: return absf(angle_difference(a, b)) < HARBOUR_GAP):
				continue
			var key := kind
			if k == 0 and kind == "defences/palisade":
				key = "defences/palisade_gate"
			items.append([chunk, _styled(_item(key, c, f, cos(a) * wall_r, sin(a) * wall_r, unit * s, a, cell, biome, id + k, 0), who)])  # along the ring
	# Canals: channels led out from the river through the fields, in lines of runs.
	if used & (1 << CANALS) and way == 1:
		var who := pl.practice_style(pid, CANALS)
		for j in [0, 1, 2].slice(0, 1 + mini(level, 2)):
			var a := rot + 0.4 + TAU * float(j) / 3.0
			for k in 4:
				var r := ring + 2.2 + float(k) * 10.0 * SceneryAssets.KM_PER_M
				items.append([chunk, _styled(_item("works/canal", c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j * 5 + k, 0), who)])  # out from the huts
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
			items.append([chunk, _styled(_item("works/drying_rack", c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j, 0), who)])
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
			items.append([chunk, _item(SHRINES[b], c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + b, 0)])
	# How they decide: the elders' ring in each village of some size (a chief's seat has its hall).
	if int(g.get("polity", 0)) == 1 and level >= 1:
		var a := rot + PI * 0.75
		var r := ring * 0.5
		items.append([chunk, _item("seats/council_ring", c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id, 0)])


func _early(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, f: Array, unit: float, biome: int, rot: float) -> void:
	var home: int = g["home"]
	var cell: int = g["cell"]
	var id: int = g["id"]
	var ca := cos(rot)
	var sa := sin(rot)
	var metres := SceneryAssets.KM_PER_M
	if home != Home.VILLAGE:
		var n := 2 if home == Home.BAND else 3
		var shelter := "early/banked" if g["insulated"] else "early/hide"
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
		var off := -2.0 if int(g["level"]) == 3 or g.get("seat", false) else 0.0
		items.append([chunk, _item("early/hearth", c, f, ca * off, sa * off, unit * 1.18, rot, cell, biome, id, HEARTH)])
	var provision: int = g["provision"]
	if provision != Provision.NONE:
		var model: String = ["", "gather", "fish", "herd", "carry", "carry"][provision]
		var to_store := provision == Provision.STORED or provision == Provision.RECOVERED
		var destination := CAMP_STORE if to_store and home == Home.CAMP else 0.0
		if to_store and home == Home.VILLAGE:
			# The first granary of the town layout (_village: ring + 0.95, behind the square).
			var tier := maxi(clampi(int(g["level"]), 0, 3), _pop_tier(g))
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


# A living place's centre where its models stand, and the radius of what it has built (layout units).
func _living_footprint(g: Dictionary) -> Array:
	var id := int(g["id"])
	var at: Vector3 = view.village_sites.get(id, SocietyView.village_direction(g).normalized())
	var tier := maxi(clampi(int(g.get("level", 2)), 0, 3), _pop_tier(g))
	var reach := 1.55 + 0.24 * float([1, 4, 7, 11][tier]) + (4.2 if int(g.get("way", 0)) == 1 else 2.6)
	return [at, reach]


# The slots of the ruins. A ruin's signature holds its stages (in steps), its works' stage and the
# living places beside it, so each is laid out again only when one of them changes.
func _want_ruins(want: Dictionary, so: Dictionary, geo: String) -> void:
	var seen := {}
	var live := {}                  # the ruin keys the marks hold now
	var per_cell := {}              # cell -> how many ruins of it are already listed (a second one stands apart from the first)
	var towns := []                 # [direction, id, tier] of the places people live in
	for g in so.get("groups", []):
		if int(g.get("home", Home.LEGACY)) in [Home.BAND, Home.CAMP]:
			continue
		towns.append([view.village_sites.get(int(g["id"]), SocietyView.village_direction(g).normalized()), int(g["id"]),
			maxi(clampi(int(g.get("level", 2)), 0, 3), _pop_tier(g))])
	var near_cos := cos(RUIN_NEAR_UNITS * PLACE_SCALE / _planet_km)
	for m in so.get("marks", []):
		var base := "ruin_%d_%d_%d" % [int(m.get("cell", -1)), int(float(m.get("years", 0.0))), int(m.get("kind", 0))]
		var slot := base
		var n := 1
		while seen.has(slot):
			n += 1
			slot = "%s_%d" % [base, n]
		seen[slot] = true
		var at: Vector3 = (m["direction"] as Vector3).normalized()
		var beside := PackedStringArray()
		for t in towns:
			if at.dot(t[0]) >= near_cos:
				beside.append("%d:%d" % [t[1], t[2]])
		var sig := "%s|%d|%d|%d|%d|%d|%s" % [geo, int(m.get("stage", 0)), int(float(m.get("stage_t", 0.0)) * 8.0),
			int(m.get("works_stage", 0)), int(float(m.get("works_stage_t", 0.0)) * 8.0), int(m.get("homes", 0)), ",".join(beside)]
		var rank: int = per_cell.get(int(m.get("cell", -1)), 0)
		per_cell[int(m.get("cell", -1))] = rank + 1
		want[slot] = [sig + "|%d" % rank, "ruin", [m, rank], at]
		live[ruin_key(m)] = true
	# A ruin that has worn away (or been dropped over the cap) leaves no site behind.
	for k in ruin_sites.keys():
		if not live.has(k):
			ruin_sites.erase(k)
			ruin_serial += 1


# Where a ruin stands: on its cell, kept clear of a living place's houses and fields. A later place on
# or beside it builds where it stands, so the old footings are set outside its ring (away from the side
# the village moved to, for a flood), not under its houses.
func _ruin_site(m: Dictionary, rank: int, extent: float, rot: float) -> Vector3:
	var at := _dry_site((m["direction"] as Vector3).normalized())
	if rank > 0:
		# Another ruin on the same cell (a village left twice): set beside the first, not over it.
		var b := rot + 2.4 * float(rank)
		at = _dry_site(_offset(at, RegionView.frame_at(at), cos(b) * extent * 1.6 * float(rank), sin(b) * extent * 1.6 * float(rank)))
	var toward: Vector3 = m.get("toward_direction", Vector3.ZERO)
	for g in _ctx["so"].get("groups", []):
		if int(g.get("home", Home.LEGACY)) in [Home.BAND, Home.CAMP]:
			continue
		var fp := _living_footprint(g)
		var vp: Vector3 = fp[0]
		var need: float = float(fp[1]) + extent + 0.8
		var gap := at.angle_to(vp) * _planet_km / PLACE_SCALE
		if gap >= need:
			continue
		var f := RegionView.frame_at(vp)
		var away := at - vp
		var b := rot
		if gap > 0.25:
			b = atan2(away.dot(f[1]), away.dot(f[2]))
		elif toward != Vector3.ZERO:
			var from_toward := vp - toward
			b = atan2(from_toward.dot(f[1]), from_toward.dot(f[2]))
		at = _dry_site(_offset(vp, f, cos(b) * need, sin(b) * need))
	return at


# The bearing (as _item's x and y) toward the nearest living place or other ruin, or INF if none is near.
func _ruin_way(m: Dictionary, at: Vector3, f: Array, extent: float) -> float:
	var best := RUIN_ROAD_UNITS
	var to := Vector3.ZERO
	for g in _ctx["so"].get("groups", []):
		if int(g.get("home", Home.LEGACY)) in [Home.BAND, Home.CAMP]:
			continue
		var vp: Vector3 = _living_footprint(g)[0]
		var d := at.angle_to(vp) * _planet_km / PLACE_SCALE
		if d > extent + 4.0 and d < best:
			best = d
			to = vp
	for o in _ctx["so"].get("marks", []):
		var op: Vector3 = (o["direction"] as Vector3).normalized()
		var d := at.angle_to(op) * _planet_km / PLACE_SCALE
		if int(o.get("cell", -1)) != int(m.get("cell", -2)) and d > extent + 4.0 and d < best:
			best = d
			to = op
	if to == Vector3.ZERO:
		return INF
	var away := to - at
	return atan2(away.dot(f[1]), away.dot(f[2]))


# The bearing toward water within a few units of a landing, or INF where there is none (the river
# has moved, or never came this way): the water lies at the radius the posts stand short of.
func _ruin_water(at: Vector3, f: Array) -> Array:
	var dirs := PackedVector3Array()
	var radii := [3.0, 5.0, 7.0]
	for i in 8:
		for r in radii:
			dirs.append(_offset(at, f, cos(TAU * i / 8.0) * r, sin(TAU * i / 8.0) * r))
	var dry := _dry_points(dirs, 0.0)
	var rivers: RiverMask = view.river_mask
	for i in 8:
		for k in radii.size():
			var d := dirs[i * radii.size() + k]
			if dry[i * radii.size() + k] == 0 or (not rivers.is_empty() and rivers.clearance(rivers.local_of(d)) < 1.2):
				return [TAU * i / 8.0, float(radii[k])]
	return [INF, 0.0]


func _ruin(m: Dictionary, rank: int, items: Array, biomes: PackedByteArray, unit: float, list: Array) -> void:
	var cell := int(m.get("cell", 0))
	var level := clampi(int(m.get("level", 1)), 0, 3)
	var n := clampi(int(m.get("homes", 3)), 2, RUIN_HOMES_MAX)
	var ring := 1.55 + 0.24 * float([1, 4, 7, 11][level])      # the village's own ring for its size
	var extent := ring * 1.24 + 0.9
	var rot := _hash(cell, 3) * TAU
	var at := _ruin_site(m, rank, extent, rot)
	var f := RegionView.frame_at(at)
	var biome := SceneryView._biome(biomes, cell)
	if biome < 0:
		biome = 8
	var rk := ruin_key(m)
	if ruin_sites.get(rk, Vector3.ZERO) != at:
		ruin_sites[rk] = at
		ruin_serial += 1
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
		var b := _ruin_way(m, at, f, extent)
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
func _harbours(pairs: Dictionary, items: Array, stretches: Array, biomes: PackedByteArray, unit: float, list: Array) -> void:
	var landings := {}              # land cell -> landing record
	# Planetwide sprint: each village by its id, once (a pass over every village for each end of
	# each sea route took 650 ms on a world of 2,200 villages).
	var by_id := {}
	for g in main.state.get("society", {}).get("groups", []):
		by_id[int(g["id"])] = g
	for k in pairs:
		var p: Dictionary = pairs[k]
		if not p["sea"]:
			continue
		var path: PackedVector3Array = p["path"]
		var wet: PackedByteArray = p["wet"]
		var n := mini(path.size(), wet.size())
		var first := -1
		var last := -1
		for i in n:
			if wet[i] == 1:
				if first < 0:
					first = i
				last = i
		if first < 1 or last < 0 or last + 1 >= n:
			continue
		var rep: Dictionary = p["routes"][0]
		for r in p["routes"]:
			if r.get("open", false):
				rep = r
				break
		var r_from := int(rep["from"])
		var r_to := int(rep["to"])
		var g_from: Dictionary = by_id.get(r_from, {})
		var g_to: Dictionary = by_id.get(r_to, {})
		var start_is_from := g_from.is_empty() or g_to.is_empty() or \
			path[0].distance_to(SocietyView.village_direction(g_from)) <= path[0].distance_to(SocietyView.village_direction(g_to))
		var p_first_id := int(rep.get("from_port", r_from)) if start_is_from else int(rep.get("to_port", r_to))
		var p_last_id := int(rep.get("to_port", r_to)) if start_is_from else int(rep.get("from_port", r_from))
		var g_first: Dictionary = by_id.get(p_first_id, {})
		var g_last: Dictionary = by_id.get(p_last_id, {})
		for end in [[path[first - 1], path[first], g_first], [path[last + 1], path[last], g_last]]:
			var land: Vector3 = (end[0] as Vector3).normalized()
			var key: int = main.sim.cell_at(land)
			var eg: Dictionary = end[2]
			var e_dist := 1e9 if eg.is_empty() else land.angle_to(SocietyView.village_direction(eg))
			var e: Dictionary = landings.get(key, {"land": land, "sea": (end[1] as Vector3).normalized(),
				"group": eg, "group_dist": e_dist, "busy": false, "storm_closed": false, "amount": 0.0, "goods": {}})
			if e_dist < float(e["group_dist"]):
				e["group"] = eg
				e["group_dist"] = e_dist
			e["busy"] = e["busy"] or bool(p["open"])
			for r in p["routes"]:
				if r.get("open", false):
					(e["goods"] as Dictionary)[int(r["good"])] = true
				elif String(r.get("closed_why", "")) == "storms close the sea":
					e["storm_closed"] = true
			e["amount"] = float(e["amount"]) + float(p["traffic"])
			landings[key] = e
	if landings.is_empty():
		return
	# Sample 12 points toward water and use _dry_points (rendered shoreline rule).
	var dirs := PackedVector3Array()
	for key in landings:
		var e: Dictionary = landings[key]
		for s in 12:
			dirs.append((e["land"] as Vector3).slerp(e["sea"], s / 11.0))
	var dry := _dry_points(dirs, 0.0)
	var known: Array = view._known()
	var li := 0
	for key in landings:
		var e: Dictionary = landings[key]
		var shore: Vector3 = e["land"]
		for s in 12:
			var at := li * 12 + s
			if at < dry.size() and dry[at] == 1:
				shore = dirs[at]
		li += 1
		var f := RegionView.frame_at(shore)
		var to_sea: Vector3 = (e["sea"] as Vector3) - shore
		var toward := Vector2(to_sea.dot(f[2]), to_sea.dot(f[1])).normalized()
		if toward == Vector2.ZERO:
			continue
		var g: Dictionary = e["group"]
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
	var storm_closed := (not busy) and (bool(e["storm_closed"]) or bool(act.get("sea_closed_by_storm", false)))
	var amount := float(e["amount"])
	harbours[id] = "busy" if busy else "idle"

	# Anchors relative to coastline (shore at 0, seaward +toward).
	var shore_pt := toward * 0.15
	var quay_xy := -toward * 0.25
	var quay_pt := _offset(c, f, quay_xy.x, quay_xy.y)
	var pier_xy := shore_pt + toward * 0.85
	var pier_tip := _offset(c, f, (shore_pt + toward * 1.9).x, (shore_pt + toward * 1.9).y)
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
		var crane := _item("dock/crane", c, f, crane_xy.x, crane_xy.y, unit * 1.0, 0.0, cell, biome, id + 6, float(SWAY))
		crane.lift_m = 0.55
		_face_neg_z(crane, crane.dir, _offset(c, f, crane_xy.x + toward.x, crane_xy.y + toward.y))
		items.append([chunk, crane, true])
		var n_boats := clampi(1 + int(log(1.0 + maxf(amount, port_flow)) / log(10.0)), 1, 4)
		for k in n_boats:
			var bp := shore_pt + toward * (0.65 + 0.52 * k) + side * (0.78 if k % 2 == 0 else -0.78)
			var b := _item("boats/moored", c, f, bp.x, bp.y, unit * 1.1, 0.0, -1, biome, id + k, float(BOB))
			b.face = _offset(c, f, bp.x + toward.x, bp.y + toward.y)
			b.lift_m = 0.2
			items.append([chunk, b, true])
		# Stage real imported / exported cargo on the stone quay apron.
		var cargo_keys: Array = []
		for gk in [3, 5, 4]:
			var flow_g := (float(pin_arr[gk]) if gk < pin_arr.size() else 0.0) + (float(pout_arr[gk]) if gk < pout_arr.size() else 0.0)
			if flow_g > 0.5 or (e["goods"] as Dictionary).has(gk):
				cargo_keys.append(String(GOOD_IMPORT_KEYS.get(gk, "cargo/salt_import")))
		if (float(pin_arr[2]) if pin_arr.size() > 2 else 0.0) + (float(pout_arr[2]) if pout_arr.size() > 2 else 0.0) > 0.5 or (e["goods"] as Dictionary).has(2):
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
			var hc := _item("vehicles/handcart", c, f, hxy.x, hxy.y, unit * 1.05, 0.0, -1, biome, id + 35, 0.0)
			hc.lift_m = 0.62
			_face_neg_z(hc, hc.dir, wh_pt)
			items.append([chunk, hc, true])
	else:
		# Storm-closed / idle: zero crane, zero bobbing boats, boats drawn ashore tilted & still, empty skids on quay.
		for k in 2:
			var bp := shore_pt - toward * (1.05 + 0.35 * k) + side * beach_sign * (0.95 + 0.65 * k)
			var b := _item("boats/rowing" if k == 0 else "boats/moored", c, f, bp.x, bp.y, unit, 0.0, -1, biome, id + k, 0.0)
			b.face = _offset(c, f, bp.x + side.x * beach_sign, bp.y + side.y * beach_sign)
			b.tilt = 0.22
			items.append([chunk, b, false])
		var sk := _item("cargo/empty_skids", c, f, (quay_xy - toward * 0.1).x, (quay_xy - toward * 0.1).y, unit * 1.0, 0.2, cell, biome, id + 40, 0.0)
		sk.lift_m = 0.62
		items.append([chunk, sk, true])

	# 3. Connecting dock-to-town road (boardwalk -> paved road + stone bridge over river_mask).
	var dock_road := PackedVector3Array()
	if not g.is_empty():
		var site := _site_of(g)
		var q_approach := _offset(c, f, (quay_xy - toward * 0.55).x, (quay_xy - toward * 0.55).y)
		var dist_km := q_approach.angle_to(site) * _planet_km
		if dist_km > 0.8 and dist_km <= 34.0:
			var steps := clampi(int(ceil(dist_km / 1.0)), 2, 34)
			var road_dirs := PackedVector3Array()
			for s in steps + 1:
				road_dirs.append(q_approach.slerp(site, float(s) / steps).normalized())
			var road_pts: PackedVector3Array = main.sim.surface_points(known[0], known[1], road_dirs, main.globe.exaggeration_now, true)
			var r_dry := _dry_points(road_dirs, -0.5)
			dock_road = road_dirs
			var rivers: RiverMask = view.river_mask
			var seg_wet := PackedByteArray()
			seg_wet.resize(steps)
			for s in steps:
				var over_river := _road_over_river(rivers, road_dirs[s], road_dirs[s + 1], 0.45 / _planet_km)
				var in_water := r_dry[s] == 0 or r_dry[s + 1] == 0
				seg_wet[s] = 1 if (over_river or in_water) else 0
			var road_u := SceneryAssets.KM_PER_M * 1.4 / _planet_km
			var s := 0
			while s < steps:
				if seg_wet[s] == 1:
					var s_end := s
					while s_end + 1 < steps and seg_wet[s_end + 1] == 1:
						s_end += 1
					stretches.append([chunk, "ways/bridge", road_pts[s], road_pts[s_end + 1], road_u, 14.0, 0.95, biome, _hash(id * 131 + s, 77), 0.0])
					s = s_end + 1
				else:
					var seg_key := "town_props/boardwalk" if s < 2 else "ways/paved"
					var seg_len := 8.0 if s < 2 else 10.0
					var seg_u := unit * 0.85 if s < 2 else road_u
					stretches.append([chunk, seg_key, road_pts[s], road_pts[s + 1], seg_u, seg_len, 0.08, biome, _hash(id * 131 + s, 77), 0.0])
					s += 1

	_harbour_layouts[id] = {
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
		if k == "ways/paved" and _road_blocked(_solids, box, (st[2] + st[3]).normalized()):
			continue
		# Include the full bridge and its height, not just the centre of the harbour.
		var bounds := AABB(st[2], Vector3.ZERO).expand(st[3]).grow(2.0 / _planet_km)
		chunk["bounds"] = (chunk["bounds"] as AABB).merge(bounds)
		var prev: PackedFloat32Array = store.get(k, PackedFloat32Array())
		prev.append_array(arr)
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
	var form: int = view.people_look.roof_form(people)
	if form <= PeopleLook.Roof.GABLE:
		return key
	var v: String = key + "_" + String(["", "steep", "flat", "round"][clampi(form, 0, 3)])
	return v if SceneryAssets.has(v + "/LOD0") else key


# A model's size in metres (its LOD0 mesh), or a default while it has no mesh.
static func _size_m(key: String, fallback: Vector3) -> Vector3:
	var m: Mesh = SceneryAssets.mesh(key + "/LOD0")
	return fallback if m == null else m.get_aabb().size


# A direction east (x) and north (y) of a place, in layout km (km at PLACE_SCALE).
func _offset(c: Vector3, f: Array, x: float, y: float) -> Vector3:
	return (c + ((f[2] as Vector3) * x + (f[1] as Vector3) * y) * PLACE_SCALE / _planet_km).normalized()


func _item(key: String, c: Vector3, f: Array, x: float, y: float, s: float, yaw: float, cell: int, biome: int, seed: int, flags: float) -> Item:
	var it := Item.new()
	it.key = key
	it.dir = _offset(c, f, x, y) if (x != 0.0 or y != 0.0) else c
	it.scale = s
	it.face = Vector3.ZERO
	it.yaw = yaw
	it.cell = cell
	it.biome = biome
	it.seed = fposmod(float(seed) * 0.6180339, 1.0)
	it.flags = flags
	return it


# Sprint 14: where a village stands. Its district's centre is on the river by the core's rules
# (and may be on the shore), but the models must not stand in the drawn water: the village moves
# to a bank of the river, the nearer dry one, clear of it by its hall's reach. Remembered for the
# pointer (SocietyView.village_sites), so it finds the village where it is drawn.
const HALL_REACH_KM := 1.9

func _site_of(g: Dictionary) -> Vector3:
	var c0 := SocietyView.village_direction(g).normalized()
	var id := int(g["id"])
	var key := [int(g["cell"]), c0, int(g.get("home", Home.LEGACY))]
	var cached: Array = _site_cache.get(id, [])
	var c: Vector3
	if not cached.is_empty() and cached[0] == key:
		c = cached[1]
	else:
		c = _inside_district(g, c0)
		_site_cache[id] = [key, c]
	if view.village_sites.get(id, c0) != c:
		view.village_sites[id] = c
		_sites_changed = true
	if c == c0:
		view.village_sites.erase(id)
	return c


# Place settled homes at a dry site in the district. Where the cell centre is
# beside a river, keep the homes on a bank of that reach, away from the water.
func _inside_district(g: Dictionary, centre: Vector3) -> Vector3:
	var home := int(g.get("home", Home.LEGACY))
	if home in [Home.BAND, Home.CAMP] or g.get("above_flood", false):
		return _dry_site(centre)
	var rivers: RiverMask = view.river_mask
	var river := -1
	if not rivers.is_empty():
		var origin: Array = rivers.nearest(rivers.local_of(centre))
		if float(origin[0]) < 5.5:
			river = int(origin[4])
	var f := RegionView.frame_at(centre)
	var cell := int(g["cell"])
	var phase := TAU * _hash(cell, 139)
	var options := PackedVector3Array()
	for i in 8:
		var a := phase + float(i) * TAU / 8.0
		var km := lerpf(3.6, 8.0, _hash(cell, 145 + i))
		var offset: Vector3 = f[2] * cos(a) + f[1] * sin(a)
		var dir := (centre + offset * (km / _planet_km)).normalized()
		if main.sim.cell_at(dir) != cell:
			continue
		if not rivers.is_empty():
			var bank := rivers.nearest(rivers.local_of(dir))
			if float(bank[0]) < HALL_REACH_KM or (river >= 0 and (int(bank[4]) != river or float(bank[0]) > 6.5)):
				continue
		options.append(dir)
	var dry := _dry_points(options, 0.0)
	for i in options.size():
		if dry[i]:
			return options[i]
	return _dry_site(centre)


func _dry_site(c0: Vector3) -> Vector3:
	var c := c0
	var rivers: RiverMask = view.river_mask
	if not rivers.is_empty():
		var p := rivers.local_of(c0)
		if rivers.clearance(p) < HALL_REACH_KM:
			var options := rivers.banks(p, HALL_REACH_KM)
			var dirs := PackedVector3Array()
			for o in options:
				dirs.append(rivers.dir_of(o))
			var dry := _dry_points(dirs, 0.0)
			for i in options.size():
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
	var known: Array = view._known()
	var exag: float = main.globe.exaggeration_now
	var pts: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, exag, true)
	var sea_m := float(main.state.get("params", {}).get("ocean_level_m", 0.0))
	var per_m := exag / (_planet_km * 1000.0)
	for i in dirs.size():
		out[i] = 1 if i < pts.size() and (pts[i].length() - 1.0) / per_m - sea_m >= DRY_MIN_M + margin_m else 0
	return out


# Fit the actual oriented base, including its corners and edge midpoints.
# Large slopes reject rigid land props rather than floating or burying them.
func _on_land(items: Array, slot: String) -> Array:
	if items.is_empty():
		return items
	var rivers: RiverMask = view.river_mask
	var dirs := PackedVector3Array()
	var candidates: Array = []
	for entry in items:
		var it: Item = entry[1]
		if not _model_bounds.has(it.key):
			continue
		var model: AABB = _model_bounds[it.key]
		var basis := _item_basis(it)
		var start := dirs.size()
		var corners := PackedVector2Array()
		for corner in [Vector2(model.position.x, model.position.z), Vector2(model.end.x, model.position.z),
				Vector2(model.end.x, model.end.z), Vector2(model.position.x, model.end.z)]:
			var edge: Vector3 = (it.dir + basis.x * corner.x + basis.z * corner.y).normalized()
			corners.append(rivers.local_of(edge))
			dirs.append(edge)
		if not rivers.is_empty() and rivers.covers_footprint(corners, 0.035):
			dirs.resize(start)
			continue
		for k in 4:
			dirs.append(dirs[start + k].slerp(dirs[start + (k + 1) % 4], 0.5))
		dirs.append(it.dir)
		candidates.append([entry, start, basis, model])
	var known: Array = view._known()
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, main.globe.exaggeration_now, true)
	var sea: float = 1.0 + (float(main.state.get("params", {}).get("ocean_level_m", 0.0)) + DRY_MIN_M) * main.globe.exaggeration_now / (_planet_km * 1000.0)
	candidates.sort_custom(func(a, b):
		var first: Item = a[0][1]
		var second: Item = b[0][1]
		return _placement_priority(first.key) < _placement_priority(second.key))
	var kept: Array = []
	var plots := {} # crop variants share a plot and the shader draws one each season
	for candidate in candidates:
		var entry: Array = candidate[0]
		var it: Item = entry[1]
		var i: int = candidate[1]
		if i + 8 >= points.size():
			continue
		var base := points[i + 8]
		var hi: float = -INF
		var lo: float = INF
		var dry := true
		for j in range(i, i + 9):
			dry = dry and points[j].length() >= sea
			var height := (points[j] - base).dot(it.dir)
			hi = maxf(hi, height)
			lo = minf(lo, height)
		var model: AABB = candidate[3]
		if not dry or hi - lo > maxf(model.size.y * it.scale * 0.55, 0.18 / _planet_km):
			continue
		var basis: Basis = candidate[2]
		# Flat props sit on the highest point under their base. Keep the
		# slight underground parts of authored walls and foundations in contact.
		var local_up := basis.transposed() * it.dir
		var radial_low := model.get_support(-local_up).dot(local_up)
		it.trim_height = hi - minf(0.0, radial_low)
		var xf := Transform3D(basis, base + it.dir * (it.trim_height + it.lift_m * it.scale))
		var bounds := xf * model
		var plot := it.key.begins_with("crop_field/")
		var same_plot := plot and plots.has(it.dir)
		if not same_plot and _solids.overlaps(bounds):
			continue
		if not same_plot:
			_solids.add(slot, bounds)
		if plot:
			plots[it.dir] = true
		kept.append(entry)
	return kept


static func _placement_priority(key: String) -> int:
	var family := key.get_slice("/", 0)
	# A new residential block must never displace a civic landmark.
	if family in ["hall", "seats"] or key == "commons/hall":
		return -1
	if key == "commons/garden":
		return 3
	if family in ["quarters", "commons", "hut", "warehouse", "granary", "dock", "town_house", "workshop", "early", "defences"]:
		return 0
	return 2 if family == "crop_field" else 1


func _place(items: Array) -> void:
	if items.is_empty():
		return
	var dirs := PackedVector3Array()
	for e in items:
		dirs.append((e[1] as Item).dir)
	var known: Array = view._known()
	var pts: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, main.globe.exaggeration_now, true)
	for i in items.size():
		var it: Item = items[i][1]
		var at: Vector3 = pts[i] if i < pts.size() else it.dir
		_append(items[i][0], it, at)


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
	var o := at + at.normalized() * (it.lift_m * it.scale + it.trim_height)
	var store: Dictionary = chunk["items"]
	var model: AABB = _model_bounds.get(it.key, AABB())
	var bounds := Transform3D(basis, o) * model
	chunk["bounds"] = (chunk["bounds"] as AABB).merge(bounds)
	if not store.has(it.key):
		store[it.key] = PackedFloat32Array()
	var a: PackedFloat32Array = store[it.key]
	a.append_array([basis.x.x, basis.y.x, basis.z.x, o.x,
		basis.x.y, basis.y.y, basis.z.y, o.y,
		basis.x.z, basis.y.z, basis.z.z, o.z,
		float(it.cell), float(it.biome), it.seed, it.flags])
	store[it.key] = a


# Lays the roads of the open land routes, each way once however many routes
# share it (their paths run through cell centres, so shared ways have the
# same points), paved where a route over it carries much. A job's data:
# [slot, sig, "roads", null, distance, edges, next edge, chunks, buckets,
# routes, next route, edge list, edge keys]; a few routes, then a few edges at a time; true once
# every road is laid.
func _roads_part(job: Array, t0: int, budget: int) -> bool:
	var known: Array = view._known()
	var geo := "%s|%.1f|%.3f|%d" % [str(known[0]), float(known[1]), main.globe.exaggeration_now,
		int(main.state.get("society", {}).get("land_serial", 0))]
	if geo != _road_geo or _road_cache.size() > 20000:
		_road_geo = geo
		_road_cache.clear()
	if job.size() < 13:
		_road_solids = AssetClearance.new(6.0 / _planet_km)
		job.resize(13)                  # (11, 12: the edges and their keys, once gathered)
		job[5] = {}                     # edge key -> [a, b, paved]
		job[6] = 0
		job[7] = []
		job[8] = {}
		var routes: Array = []
		var pairs: Dictionary = _ctx["pairs"]
		for k in pairs:
			if pairs[k]["open"]:
				routes.append(pairs[k])
		job[9] = routes
		job[10] = 0
	# The ways: each dry edge between two cells once (inland routes and overland legs of sea routes).
	var edges: Dictionary = job[5]
	var routes: Array = job[9]
	while int(job[10]) < routes.size():
		if Time.get_ticks_usec() - t0 >= budget:
			return false
		var p: Dictionary = routes[job[10]]
		job[10] = int(job[10]) + 1
		var path: PackedVector3Array = p["path"]
		var modes: PackedByteArray = p["modes"]
		var paved := float(p["traffic"]) >= PAVED_TRAFFIC
		for i in path.size() - 1:
			if i >= modes.size() or modes[i] != TradeView.TravelMode.LAND:
				continue
			var ha := hash(path[i])
			var hb := hash(path[i + 1])
			var ek := mini(ha, hb) * 1000003 + maxi(ha, hb)
			if edges.has(ek):
				if paved:
					edges[ek][2] = true
			else:
				edges[ek] = [path[i], path[i + 1], paved]
	if job[11] == null:
		job[11] = edges.values()
		job[12] = edges.keys()
	var all: Array = job[11]
	var keys: Array = job[12]
	var n_edges := all.size()
	var buckets: Dictionary = job[8]
	var unit := SceneryAssets.KM_PER_M / _planet_km
	var i: int = job[6]
	while i < n_edges:
		if Time.get_ticks_usec() - t0 >= budget:
			job[6] = i
			return false
		var e: Array = all[i]
		var ek: int = keys[i]
		var pts: PackedVector3Array
		if _road_cache.has(ek):
			pts = _road_cache[ek]
		else:
			var a := (e[0] as Vector3).normalized()
			var b := (e[1] as Vector3).normalized()
			var n := maxi(1, int(ceil(a.angle_to(b) * _planet_km / ROAD_STEP_KM)))
			var dirs := PackedVector3Array()
			for s in n + 1:
				dirs.append(a.slerp(b, float(s) / n))
			pts = main.sim.surface_points(known[0], known[1], dirs, main.globe.exaggeration_now, true)
			_road_cache[ek] = pts
		if pts.size() >= 2:
			var mid := pts[pts.size() / 2]
			var q := mid * (_planet_km / ROAD_CHUNK_KM)
			var bk := "%d_%d_%d" % [int(floor(q.x)), int(floor(q.y)), int(floor(q.z))]
			if not buckets.has(bk):
				buckets[bk] = [Vector3.ZERO, {}, AABB(mid, Vector3.ZERO)]
			var bucket: Array = buckets[bk]
			bucket[0] = (bucket[0] as Vector3) + mid
			var bounds: AABB = bucket[2]
			for pt in pts:
				bounds = bounds.expand(pt)
			bucket[2] = bounds
			var key := "ways/" + ("paved" if e[2] else "track")
			var pieces: Dictionary = bucket[1]   # key -> [PackedFloat32Array] (joined at the end:
			if not pieces.has(key):              # a packed array read from a dictionary is a copy)
				pieces[key] = []
			for s in pts.size() - 1:
				var a := pts[s]
				var b := pts[s + 1]
				var model: AABB = _model_bounds.get(key, AABB())
				if _road_over_river(view.river_mask, a, b, maxf(-model.position.x, model.end.x) * unit):
					continue
				var piece := _stretch_segment(a, b, unit, 10.0, 0.24, 8, _hash(ek, s), 0.0)
				if piece.is_empty():
					continue
				var box := AssetClearance.transform_at(piece, 0) * model
				var up := (a + b).normalized()
				if not _road_blocked(_solids, box, up):
					(pieces[key] as Array).append(piece)
					_road_solids.add("roads", box.merge(AABB(box.position + up * (0.22 / _planet_km), box.size)))
		i += 1
	job[6] = i
	_far_road_edges.clear()
	for ei in all.size():
		_far_road_edges.append([keys[ei], bool((all[ei] as Array)[2])])
	_far_roads_dirty = true
	road_clearance = _road_solids
	_solid_dirty = true
	for bk in buckets:
		var bucket: Array = buckets[bk]
		var items := {}
		var pieces: Dictionary = bucket[1]
		for key in pieces:
			var arr := PackedFloat32Array()
			for piece in pieces[key]:
				arr.append_array(piece)
			items[key] = arr
		var chunk := _chunk((bucket[0] as Vector3).normalized(), items, true)
		chunk["bounds"] = (bucket[2] as AABB).grow(2.0 / _planet_km)
		(job[7] as Array).append(chunk)
	return true


# Test above the road as well, including houses seated above sloping ground.
func _road_blocked(solids: AssetClearance, box: AABB, up: Vector3) -> bool:
	var raised := AABB(box.position + up * (0.75 / _planet_km), box.size)
	return solids != null and solids.overlaps(box.merge(raised))


# A road ribbon can hit a river even when its centre line stays on the bank.
static func _road_over_river(mask: RiverMask, a: Vector3, b: Vector3, half_width: float) -> bool:
	if mask.is_empty() or a.is_equal_approx(b):
		return false
	var side := (a + b).cross(b - a).normalized() * half_width
	var corners := PackedVector2Array([mask.local_of(a - side), mask.local_of(a + side),
		mask.local_of(b + side), mask.local_of(b - side)])
	return mask.covers_footprint(corners, 0.02)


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
	if not active():
		return
	# The frame a snapshot arrives on is already the heaviest: the places wait a frame.
	var version: int = main.state.get("version", -1)
	if version != _seen_version:
		_seen_version = version
		return
	if not main.state.get("paused", false):
		_paused_ms = -1
	elif _paused_ms < 0:
		_paused_ms = Time.get_ticks_msec()
	var frame := Engine.get_process_frames()
	var laid_out := false
	if not _due.is_empty() and frame > _due_frame:
		var t1 := Time.get_ticks_usec()
		var st := _due
		_due = {}
		_check(st)
		main._prof("places_check", t1)
	elif not _layout_due.is_empty() and frame > _layout_frame:
		var t1 := Time.get_ticks_usec()
		var st := _layout_due
		_layout_due = {}
		_layout(st)
		main._prof("places_layout", t1)
		laid_out = true
	# The jobs start on the frame after the layout.
	if (not _jobs.is_empty() or _chunks_dirty) and not laid_out:
		_work()
	if not _chunks.is_empty():
		var t0 := Time.get_ticks_usec()
		var now := Time.get_ticks_msec()
		if now - _scan_ms >= 100:
			_scan_ms = now
			_assign_bands(false)
		main._prof("places", t0)
	if not _pending.is_empty():
		_upload()


func apply_quality() -> void:
	_set_ranges()
	if not _chunks.is_empty():
		_assign_bands(true)


func set_lighting(sun: Vector3, day_night: float, night_lvl := 0.03) -> void:
	if _far_road_mat != null:
		_far_road_mat.set_shader_parameter("sun_dir", sun)
		_far_road_mat.set_shader_parameter("day_night", day_night)
		_far_road_mat.set_shader_parameter("night_level", night_lvl)


func _rebuild_far_roads() -> void:
	if _far_roads == null:
		return
	if _far_road_edges.is_empty():
		_far_roads.mesh = null
		_far_roads.visible = false
		return
	var verts := PackedVector3Array()
	var norms := PackedVector3Array()
	var uvs := PackedVector2Array()
	var cols := PackedColorArray()
	var mask: RiverMask = view.river_mask
	var track_half := 0.42 / _planet_km
	var paved_half := 0.56 / _planet_km
	var lift_r := 0.000080
	for entry in _far_road_edges:
		var ek: int = entry[0]
		var paved: bool = entry[1]
		var pts: PackedVector3Array = _road_cache.get(ek, PackedVector3Array())
		if pts.size() < 2:
			continue
		var hw := paved_half if paved else track_half
		var col := Color(1.0, 1.0, 1.0, 1.0 if paved else 0.0)
		for s in pts.size() - 1:
			var a := pts[s]
			var b := pts[s + 1]
			var mid := (a + b) * 0.5
			var up := mid.normalized()
			if _road_over_river(mask, a, b, hw):
				continue
			var fwd := b - a
			if fwd.length_squared() < 1e-16:
				continue
			var side := up.cross(fwd).normalized() * hw
			var al := a + a.normalized() * lift_r
			var bl := b + b.normalized() * lift_r
			var a0 := al - side
			var a1 := al + side
			var b0 := bl - side
			var b1 := bl + side
			var road_box := AABB(a0, Vector3.ZERO).expand(a1).expand(b0).expand(b1)
			if _road_blocked(solid_clearance, road_box, up):
				continue
			verts.append_array([a0, a1, b0, a1, b1, b0])
			norms.append_array([up, up, up, up, up, up])
			uvs.append_array([Vector2(-1.0, 0.0), Vector2(1.0, 0.0), Vector2(-1.0, 1.0), Vector2(1.0, 0.0), Vector2(1.0, 1.0), Vector2(-1.0, 1.0)])
			cols.append_array([col, col, col, col, col, col])
	if verts.is_empty():
		_far_roads.mesh = null
		_far_roads.visible = false
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = norms
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_far_roads.mesh = mesh
	_far_roads.visible = true


# Keep layout and bounds in memory. Upload only chunks around the view,
# using the existing near-distance hysteresis for the more detailed meshes.
func _assign_bands(force: bool) -> void:
	var cam: Camera3D = main.region_view.camera
	if cam == null:
		return
	var cp := cam.global_position
	var planes := cam.get_frustum()
	var rs := GraphicsQuality.range_scale()
	var mid := {}
	var near := {}
	var min_town_d := INF
	var min_road_d := INF
	for ch in _chunks:
		var bounds: AABB = ch["bounds"]
		if not CameraCull.includes(planes, cp, bounds.get_center(), bounds.size.length() * 0.5):
			continue
		var id: int = ch["id"]
		mid[id] = true
		var d := cp.distance_to(ch["centre"]) * _planet_km
		var is_road: bool = ch["road"]
		if is_road:
			min_road_d = minf(min_road_d, d)
		else:
			min_town_d = minf(min_town_d, d)
		var edge: float = (ROAD_EDGE_KM if is_road else NEAR_EDGE_KM) * rs
		if d < edge * (NEAR_OUT if _near.has(id) else NEAR_IN):
			near[id] = true
	_min_town_d = min_town_d
	_min_road_d = min_road_d
	_update_tier_visibility(rs)
	var mid_changed := force or mid != _mid
	var near_changed := force or near != _near
	if not mid_changed and not near_changed:
		return
	_mid = mid
	_near = near
	if mid_changed:
		_by_key = _batches(mid)
	if near_changed:
		_near_by_key = _batches(near)
	if force:
		_initial_upload = true
		_pending.clear()
	for mk in _mmi:
		if (near_changed if (mk as String).ends_with("LOD0") else mid_changed) and not _pending.has(mk):
			_pending.append(mk)


func _batches(ids: Dictionary) -> Dictionary:
	var batches := {}
	for ch in _chunks:
		if not ids.has(ch["id"]):
			continue
		for k in ch["items"]:
			if not batches.has(k):
				batches[k] = []
			(batches[k] as Array).append(ch)
	return batches


func _tier_max_km(tier: String, rs: float) -> float:
	if tier == "prop_fine":
		return (185.0 + 30.0 + 25.0) * rs
	if tier == "prop_mid":
		return (270.0 + 40.0 + 25.0) * rs
	if tier == "road":
		return (275.0 + 45.0 + 35.0) * rs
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
	var budget := UPLOAD_US_INIT if _initial_upload else UPLOAD_US
	var max_items := 999 if _initial_upload else 2
	var uploaded := 0
	var rs := GraphicsQuality.range_scale()
	while not _pending.is_empty() and uploaded < max_items and (uploaded == 0 or Time.get_ticks_usec() - t0 < budget):
		var mk: String = _pending.pop_front()
		var k := mk.substr(0, mk.length() - 5)
		var by: Dictionary = _near_by_key if mk.ends_with("LOD0") else _by_key
		if _fill(mk, by.get(k, []), rs):
			uploaded += 1
	if _pending.is_empty():
		_initial_upload = false
	main._prof("places_upload", t0)


# Fills one mesh's buffer from chunks (unless it already holds just those). Returns true if GPU buffer changed.
func _fill(mk: String, chunks: Array, rs := -1.0) -> bool:
	var inst := _mmi[mk] as MultiMeshInstance3D
	var mm := inst.multimesh
	var k := mk.substr(0, mk.length() - 5)
	var ids := PackedInt32Array()
	for ch in chunks:
		ids.append(ch["id"])
	var sig := str(hash(ids)) + ":" + str(ids.size())
	if sig == _mk_sig.get(mk, "-"):
		return false
	_mk_sig[mk] = sig
	var b := PackedFloat32Array()  # (packed arrays copy on access: join into a local)
	for ch in chunks:
		b.append_array((ch["items"] as Dictionary)[k])
	var count := b.size() / 16
	instances_drawn += count - mm.instance_count
	if mm.instance_count != count:
		mm.instance_count = count
	var rs_val := rs if rs > 0.0 else GraphicsQuality.range_scale()
	inst.visible = count > 0 and _tier_visible(mk, rs_val)
	if count > 0:
		mm.buffer = b
	return true


# Each node's distance band in world units (lod_near, lod_far, foliage_blend, fade_out).
func _set_ranges() -> void:
	var rs := GraphicsQuality.range_scale()
	_ranges_key = "%.1f|%.2f" % [_planet_km, rs]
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
		# Only close architecture casts on High. Keep crowds, fields, distant
		# buffers and small props out of the shadow passes.
		var building := item_key.get_slice("/", 0) in ["quarters", "commons", "hall", "hut", "seats", "town_house", "granary", "warehouse"]
		var detailed := lod0 and building and GraphicsQuality.level() == GraphicsQuality.HIGH
		inst.lod_bias = 4.0 if detailed else 1.0
		inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if detailed else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		inst.set_instance_shader_parameter("lod_near", 0.0 if lod0 else d0 / _planet_km)
		inst.set_instance_shader_parameter("lod_far", (d0 if lod0 else d1) / _planet_km)
		inst.set_instance_shader_parameter("foliage_blend", Vector2(0.0 if lod0 else b0, b0 if lod0 else b1) / _planet_km)
		inst.set_instance_shader_parameter("fade_out", 0.0 if lod0 else fo / _planet_km)
	if _far_road_mat != null:
		_far_road_mat.set_shader_parameter("planet_km", _planet_km)
		_far_road_mat.set_shader_parameter("road_handoff_km", Vector2(ROAD_HANDOFF_MIN_KM, ROAD_HANDOFF_MAX_KM) * rs)
