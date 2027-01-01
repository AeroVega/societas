# The people on the land (sprint 6): their settlements, the known land's
# rivers in the close-up view, and badges where trouble is coming. Everything
# drawn here comes from the snapshot; this only places and colours it.
#
# - Settlements: one marker a group, sized by its people, warm when fed,
#   orange when the year ahead looks thin, red when they are hungry; pale
#   for bands of foragers.
# - Rivers: ribbons along the drainage's courses, wider for bigger rivers,
#   pale and thin when low, broad and muddy when high.
# - Trouble badges: amber for a warning, red for hunger. Weather tools
#   preview where their moved moisture would go.
# Sprint 7:
# - Peoples: each people's land a soft disc of its own colour under each
#   settlement, and its name over its biggest place.
# - Routes between peoples that have met: pale where they only meet, amber
#   with traffic moving along it where they trade, red where they raid.
# - Places left after a raid, a war or a flood, as quiet broken rings (see Ruins That Remain below).
# - Voices: a few of the latest, close up, by the place that spoke.
# - The river tool's preview: the new course in blue, the old bed in sand.
# Sprint 8:
# - A village whose people remember a flood there stands above the flood
#   line, toward its higher side; its old site stays on the riverbank as
#   the footings of houses on a patch of bare ground, joined to the village
#   by a worn path, and labelled close up. (Old sites now draw as ruins, below.)
# Ruins That Remain:
# - Every mark in the snapshot is a ruin: a place someone left or burned, kept for centuries and
#   thinning stage by stage (fresh, weathered, overgrown, a mound, a trace). Close up, PlacesView
#   draws its houses, the cause's piece and the works that outlast it. From the regional zoom out
#   (and over the globe) a ruin is only a quiet, low-contrast broken ring of weathered stone
#   colour (a little cooler for a flood, darker for a fire), smaller than a settlement's marker, with no
#   badge, glow or label, and fading with the age the simulation gives (the trace is nearly gone), so it
#   reads as old and is not taken for a living place or for trouble. The rings are redrawn only
#   when a ruin's stage steps, not every frame.
# - Every ruin still showing can be pointed at and clicked, close up or from afar, whatever ended it:
#   the tip names how it ended, when it was left and how long ago, who lived there, what is left of it,
#   any later people who settled beside it, and a click opens the record (ruin_lines, ruin_at).
class_name SocietyView
extends Node3D

const RIVER_LIFT_M := 0.025       # skiff paths ride just above the sampled ground
enum RiverPassage { DRY, SHALLOW, RAPIDS, OPEN, LAKE, MOUTH }
# Sprint 8 (presentation, logged): a village above the flood line stands this
# share of the way from its district's centre (on the river) toward its higher
# neighbour; its old site stays on the riverbank.
const VILLAGE_SHIFT := 0.46

const GPU_RIVER_WINDOW_KM := 1250.0
const GPU_RIVER_RECENTER_KM := 250.0
const GPU_RIVER_LOW := 0.06          # a flight's place counts once it is this near the ground (planet radii)

var main: Node
var _settlements: MultiMeshInstance3D
var _river_geometry_key := ""
var _river_place_key := ""
var _has_river_segments := false
var village_sites := {}              # sprint 14: group id -> where its models stand when that isn't its district's centre (off the river)
var river_mask := RiverMask.new()   # sprint 14: where the drawn rivers run, for what stands on the land to keep off
var _mask_serial := 0
var river_geometry_serial := 0
var _river_gpu_task := -1
var _river_gpu_box: Array = []
var _river_gpu_serial := 0
var _river_colour_key := ""
var _courses: Array = []
var _courses_task := -1          # the same worked out on a worker, while a flight goes on
var _courses_box: Array = []
var _river_state_texture: ImageTexture
var _river_clock := 0.0
var _river_base_sphere_key := ""
var _river_generation := -1       # the world whose rivers are drawn (grid_generation)
var _rivers_ms := 0
var _river_next_serial := 0
var _river_build_task := -1
var _river_build_serial := 0
var _river_build_box: Array = []
var _rivers_pending := false
var _sites_pending := false
var _farms_pending := false
var _sites_farms_ms := 0
var _sites_farms_key := ""
var _site_prefetch := -1
var _site_prefetch_key := ""
var _farm_task := -1
var _farm_needed := false
var _fields_shown := -1.0         # u_fields_shown as it was last set
var _farm_ready := false
var _farm_task_has_sites := false
var _sites_requeue := false
var _sites_req_land := 0
var _sites_req_rivers := 0
var _preview_rp_ref: Dictionary = {}
var _preview_fast_key := ""
var _land_tools_dirty := true
var _land_tools_close := false
var river_passage_key := 0
var _settle_key := ""
var _settle_base_key := ""
var _settle_ms := 0
var _symbol_km := 0.0              # the planet radius the symbols' near fades were last set for (map_symbols.gd)
var _voices_ms := 0
# Sprint 7.
const PEOPLE_COLOURS := Palette.PEOPLE
const VOICE_SECONDS := 9.0
const VOICES_SHOWN := 3
const RECURRING_MARKS_SHOWN := 3
var _lands: MultiMeshInstance3D
var _marks_mm: MultiMeshInstance3D
var _cones: MultiMeshInstance3D     # Restless Ground: the volcanoes in and near the known land
var _plumes: MultiMeshInstance3D    # and the steam over those that stir
var _ground_key := ""
var _traffic: MultiMeshInstance3D
var _routes: MeshInstance3D
var _preview_lines: MeshInstance3D
var _family := preload("res://scripts/ui/flame_map.gd").new()
var _wind_path := preload("res://scripts/ui/wind_path.gd").new()
var _weather_marks := preload("res://scripts/ui/weather_marks.gd").new()
var atlas_overlay := AtlasOverlay.new()
var _overlay: Control              # names and voices, laid out on the screen over their places
var _names: Array = []             # [{label: Label, anchor: Vector3, weight: float}]
var glyphs := MapGlyphs.new()                  # the land's hand-inked trees, peaks, dunes and waves for the high views
var _place_names := SettlementLabels.new()   # towns', cities' and (close in) villages' names on the map
var _route_key := ""
var _route_fast_key := ""
var _route_base_key := ""
var _route_ms := 0
var _route_contacts_ref: Array = []
var _route_lines: Array = []      # [{points: PackedVector3Array, state: int}]
var _route_serial := 0  # changes whenever _route_lines does
var _traffic_key: Array = []  # what the traffic dots were last written for
var _marks_key := ""
var _marks_fast_key := ""
var _marks_arr_ref: Array = []
var _sites_fast_key := ""
var _sites_marks_ref: Array = []
var _war_fast_key := ""
var _war_contacts_ref: Array = []
var _names_key := ""
var _preview_key := ""
var _voice_seen := -1             # the newest voice already shown
var _recurring_marks: Array = []
var _recurring_key := ""
var _recurring_layout := "invalid"
var _recurring_focus_ms := 0
var _voice_key_seen := -1         # the chronicles' change key last read
var _names_ms := 0
var _voice_labels: Array = []     # [{label: Control, anchor: Vector3, until: msec}]
var _landmark_labels: Dictionary = {}
var _landmark_block: BoxMesh
var _sight_list: Array = []       # Towns and Cities: the volcanoes, and the faults that broke, the pointer can name
var _sight_points := PackedVector3Array()
# Restless Ground: each volcano the peoples could know, a low cone on the
# land (dark rock; fresh from an eruption, darker still), with a pale column
# of steam over one that stirs. Faults have no mark: the ground looks the same
# until it breaks.
func _sync_ground(state: Dictionary) -> void:
	var cones: Array = []
	var broken: Array = []   # Towns and Cities: faults that have broken in the record, which the pointer can name
	for g in state.get("ground_sights", []):
		if g.get("eruption", false):
			cones.append(g)
		elif float(g.get("since_years", -1.0)) >= 0.0:
			broken.append(g)
	var close: bool = main.region_view.close
	var settled_rev: int = main.region_view.terrain_revision if (close and main.region_view.is_settled()) else 0
	var key := "%d|%d|%s|%.3f|%d" % [cones.size(), broken.size(), str(close), _exaggeration(), settled_rev]
	for g in cones + broken:
		key += "|%d:%s:%d:%s" % [int(g["feature"]), str(g["stirring"]), int(float(g["since_years"]) / 10.0), String(g.get("name", ""))]
	if key == _ground_key:
		return
	_ground_key = key
	var cmm := _cones.multimesh
	var pmm := _plumes.multimesh
	cmm.instance_count = cones.size()
	var stirring := 0
	for g in cones:
		stirring += 1 if g["stirring"] else 0
	pmm.instance_count = stirring
	_sight_list = cones + broken
	_sight_points = PackedVector3Array()
	if _sight_list.is_empty():
		return
	var known: Array = _known()
	var dirs := PackedVector3Array()
	for g in _sight_list:
		dirs.append(g["direction"])
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	_sight_points = points
	var base_km := 14.0 if close else 28.0
	var p := 0
	for i in cones.size():
		var g: Dictionary = cones[i]
		var at: Vector3 = points[i] if i < points.size() else dirs[i]
		var since := float(g["since_years"])
		var fresh := since >= 0.0 and since < 30.0
		cmm.set_instance_transform(i, _cone_at(at, base_km, base_km * 0.45))
		cmm.set_instance_color(i, Color(0.10, 0.08, 0.08) if fresh else Color(0.26, 0.22, 0.20))
		if g["stirring"]:
			pmm.set_instance_transform(p, _cone_at(at + at.normalized() * (base_km * 0.45 / _planet_km()), base_km * 0.35, base_km * 1.6))
			pmm.set_instance_color(p, Color(0.92, 0.92, 0.90, 0.55))
			p += 1


func _cone_multimesh(node_name: String, top: float, bottom: float, alpha: float) -> MultiMeshInstance3D:
	var inst := MultiMeshInstance3D.new()
	inst.name = node_name
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var cone := CylinderMesh.new()
	cone.top_radius = top
	cone.bottom_radius = bottom
	cone.height = 1.0
	cone.radial_segments = 16
	cone.rings = 1
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	mat.roughness = 0.95
	if alpha < 1.0:
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	cone.material = mat
	mm.mesh = cone
	inst.multimesh = mm
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


# A cone standing on the ground at a point: `km` across its base, `tall_km`
# high. A marker's shape, not the land's: no height exaggeration.
func _cone_at(point: Vector3, km: float, tall_km: float) -> Transform3D:
	var up := point.normalized()
	var r := km * 0.5 / _planet_km()
	var h := tall_km / _planet_km()
	var basis := Basis.looking_at(up.cross(Vector3.RIGHT if absf(up.y) > 0.9 else Vector3.UP).normalized(), up)
	basis = Basis(basis.x * r, up * h, basis.z * r)
	return Transform3D(basis, point + up * h * 0.5)


# Sprint 8: old village sites.
var _sites_key := ""
# Sprint 9: what the pointer can ask about (filled as each layer is placed),
# and the pins where time stopped for something.
var _trouble_badges := {}  # group id -> projected button and its current trouble
var _unclustered_troubles: Array = []
var _cluster_badges := []  # News That Scales: regional trouble signs at a distance
var _cluster_zoom_key := ""
var _trouble_key := ""
var _trouble_ms := 0
var _river_reaches := {}
var _river_indices := {}
var _selected_river := Vector3.ZERO
var _focus_ruin_dir := Vector3.ZERO
var _mark_list: Array = []
var _mark_points := PackedVector3Array()
var _site_list: Array = []
var _site_points := PackedVector3Array()
var _pins: Array = []              # [{button: Button, anchor: Vector3, direction, title, text, colour, made_ms, ran_ms}]
const PIN_SECONDS := 10.0          # a pin stays this long once time runs again
# Sprint 9 (phase 2): the land each people uses, and routes' traffic.
var _territory: MeshInstance3D     # zoom-adaptive edge-weighted territory tint + contested hatching
var _outline: MeshInstance3D       # soft glowing cartographic ink borders
var _territory_mat: ShaderMaterial
var _outline_mat: ShaderMaterial
var _war_mat: ShaderMaterial
var _route_mat: ShaderMaterial
var _settlement_mat: ShaderMaterial
var _far_towns_mat: ShaderMaterial
var _marks_mat: ShaderMaterial
var trade: TradeView               # sprint 11: goods routes and boats
var industry: IndustryView         # lines, trains and steamers
var crossings: CrossingView        # where routes cross rivers: fords, ferries and bridges
var places: PlacesView             # sprint 13: the villages, harbours, roads and ruins as models
var people_look := PeopleLook.new() # each people's colours and forms, and the textures the shaders read (people_look.gd)
const CLUSTER_W := 256                  # cluster_look: per settlement instance (snapshot group order), wall then roof colour
const CLUSTER_ROWS := 8                 # (a band of two rows per CLUSTER_W instances; planetwide: grows with the groups)
var _cluster_img: Image
var _cluster_tex: ImageTexture
var _look_bound := false
var town_activity: TownActivityView # close-up live town carts, porters and villagers
var scenery: SceneryView           # sprint 13: trees and stones on the land close up
var _placement_serial := 0   # counts _forget_placement: the territory's placed points go with it
var _territory_key := ""
var _traffic_phase := 0.0          # how far the dots have travelled (follows time: still when paused)
var _traffic_ms := 0
var _traffic_upload_ms := 0
const TRAFFIC_DOTS_MAX := 96       # all routes together
const TRAFFIC_DOTS_ROUTE := 8
const PINS_SHOWN := 4
# Sprint 14: the overlays rest quietly and the one under the pointer shows (hover_info says which).
const ROUTE_REST_ALPHA := 0.30      # a contact's line at rest, a trade's and a raid's firmer
const ROUTE_TRADE_ALPHA := 0.50
const ROUTE_RAID_ALPHA := 0.60
const FOCUS_COLOUR := Color(1.0, 0.95, 0.80, 0.92)
const PASS_SITE := Color(0.55, 1.0, 0.62)
const PREVIEW_PX := 5.0           # and a moved river's new and old courses'
var _focus := {}                   # route under the pointer, with its path and colour
var _line_dist := 1.0              # the camera's distance those lines were last laid for (_line_km)
var _focus_lines: MeshInstance3D
var _focus_key := ""
var _pinned_lines: MeshInstance3D
var _pinned_key := ""


func setup(main_node: Node) -> void:
	main = main_node
	_settlement_mat = ShaderMaterial.new()
	_settlement_mat.shader = load("res://assets/shaders/settlement_cluster.gdshader")
	_cluster_img = Image.create(CLUSTER_W, CLUSTER_ROWS, false, Image.FORMAT_RGBA8)
	_cluster_tex = ImageTexture.create_from_image(_cluster_img)
	_settlement_mat.set_shader_parameter("cluster_look", _cluster_tex)
	_settlements = MultiMeshInstance3D.new()
	_settlements.name = "Settlements"
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.use_custom_data = true
	var cluster_mesh := _build_settlement_mesh()
	cluster_mesh.surface_set_material(0, _settlement_mat)
	mm.mesh = cluster_mesh
	_settlements.multimesh = mm
	_settlements.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_settlements.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_settlements)
	_far_towns_mat = ShaderMaterial.new()
	_far_towns_mat.render_priority = -25   # on the ground: under the air (air_view.gd, -20)
	_far_towns_mat.shader = load("res://assets/shaders/settlement_far.gdshader")
	_far_towns_mat.set_shader_parameter("cluster_look", _cluster_tex)
	var far_towns := MultiMeshInstance3D.new()
	far_towns.name = "FarTowns"
	far_towns.multimesh = mm
	far_towns.material_override = _far_towns_mat
	far_towns.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	far_towns.custom_aabb = _settlements.custom_aabb
	add_child(far_towns)
	# Sprint 7: marks, routes and their traffic, names, voices, the river preview.
	# Territory readability is now handled by the zoom-adaptive cartographic tint & borders
	# instead of overlapping opaque halo discs.
	_lands = _disc_multimesh("PeoplesLand", 0.0)
	_lands.visible = false
	_marks_mat = ShaderMaterial.new()
	_marks_mat.shader = load("res://assets/shaders/far_mark.gdshader")
	_marks_mm = _ruin_mark_multimesh("Marks", _marks_mat)
	_cones = _cone_multimesh("Volcanoes", 0.25, 1.0, 1.0)
	_plumes = _cone_multimesh("Steam", 0.9, 0.35, 0.45)
	_traffic = MultiMeshInstance3D.new()
	_traffic.name = "Traffic"
	var tmm := MultiMesh.new()
	tmm.transform_format = MultiMesh.TRANSFORM_3D
	tmm.use_colors = true
	var dot := SphereMesh.new()
	dot.radius = 1.0
	dot.height = 2.0
	dot.radial_segments = 8
	dot.rings = 4
	dot.material = _unshaded(1.0)
	tmm.mesh = dot
	_traffic.multimesh = tmm
	_traffic.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_traffic.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_traffic)
	_route_mat = ShaderMaterial.new()
	_route_mat.shader = load("res://assets/shaders/trade_route.gdshader")
	_routes = _shader_mesh_instance("Routes", _route_mat)
	_territory_mat = ShaderMaterial.new()
	_territory_mat.shader = load("res://assets/shaders/cartographic_territory.gdshader")
	_territory = _shader_mesh_instance("Territory", _territory_mat)
	_outline_mat = ShaderMaterial.new()
	_outline_mat.shader = load("res://assets/shaders/cartographic_border.gdshader")
	_outline_mat.set_shader_parameter("war_pulse", 0.0)
	_outline = _shader_mesh_instance("Outline", _outline_mat)
	_war_mat = ShaderMaterial.new()
	_war_mat.shader = load("res://assets/shaders/cartographic_border.gdshader")
	_war_mat.set_shader_parameter("war_pulse", 1.0)
	_preview_lines = _line_instance("RiverPreview")
	var layer := CanvasLayer.new()
	layer.name = "Labels"
	layer.layer = 0  # over the land, under the interface
	add_child(layer)
	_overlay = Control.new()
	_overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_overlay.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(_wind_path)
	_wind_path.setup(self)
	layer.add_child(_overlay)
	layer.add_child(atlas_overlay)
	atlas_overlay.setup(self)
	_overlay.add_child(_weather_marks)
	_weather_marks.setup(self)
	_overlay.add_child(_family)
	_family.setup(self)
	_place_names.setup(self, _overlay)
	# Sprint 11: goods on the move, and boats.
	trade = TradeView.new()
	add_child(trade)
	trade.setup(main, self)
	industry = IndustryView.new()
	add_child(industry)
	industry.setup(main, self)
	# River crossings: the fords, ferries and bridges the simulation says the routes use.
	crossings = CrossingView.new()
	add_child(crossings)
	crossings.setup(main, self)
	# Sprint 13: places and the land's scenery drawn with models made in Blender.
	places = PlacesView.new()
	add_child(places)
	await places.setup(main, self)
	town_activity = TownActivityView.new()
	add_child(town_activity)
	town_activity.setup(main, self)
	scenery = SceneryView.new()
	main.world_root.add_child(scenery)   # the land has its stones and trees before it has people, when this view is hidden
	scenery.setup(main)
	add_child(glyphs)
	glyphs.setup(main, self)
	apply_quality()


func clear() -> void:
	_join_site_prefetch()
	_finish_territory(true)
	_finish_farms(true)
	_finish_river_build(true)
	_finish_river_gpu(true)
	_finish_courses(true)
	_farm_ready = false
	_farm_needed = false
	_settlements.multimesh.instance_count = 0
	main.region_view.set_river_mask(RiverMask.new())
	_courses.clear()
	_river_reaches.clear()
	_river_indices.clear()
	_selected_river = Vector3.ZERO
	_mask_serial += 1
	river_geometry_serial += 1
	_river_gpu_serial += 1
	if atlas_overlay != null:
		atlas_overlay.clear()
	river_mask = RiverMask.new()
	river_mask.serial = _mask_serial
	_river_geometry_key = ""
	_river_base_sphere_key = ""
	_rivers_ms = 0
	_river_next_serial = maxi(_river_next_serial, river_geometry_serial)
	_rivers_pending = false
	_sites_pending = false
	_farms_pending = false
	_sites_farms_ms = 0
	_sites_farms_key = ""
	_site_prefetch_key = ""
	_land_tools_dirty = true
	_river_place_key = ""
	_has_river_segments = false
	_river_colour_key = ""
	_settle_key = ""
	_settle_base_key = ""
	_settle_ms = 0
	_recurring_key = ""
	_recurring_layout = "invalid"
	for mark in _recurring_marks:
		(mark["button"] as Node).queue_free()
	_recurring_marks.clear()
	_lands.multimesh.instance_count = 0
	_cones.multimesh.instance_count = 0
	_plumes.multimesh.instance_count = 0
	_ground_key = ""
	_territory.mesh = null
	_outline.mesh = null
	_territory_key = ""
	_marks_mm.multimesh.instance_count = 0
	_set_focus_ruin(Vector3.ZERO)
	_sites_key = ""
	_sites_fast_key = ""
	_traffic.multimesh.instance_count = 0
	_routes.mesh = null
	_preview_lines.mesh = null
	_route_key = ""
	_route_fast_key = ""
	_route_base_key = ""
	_route_ms = 0
	_marks_key = ""
	_marks_fast_key = ""
	_names_key = ""
	_preview_key = ""
	_preview_rp_ref = {}
	_preview_fast_key = ""
	_route_lines.clear()
	_route_serial += 1
	_clear_names()
	for v in _voice_labels:
		(v["label"] as Node).queue_free()
	_voice_labels.clear()
	_voice_seen = -1
	clear_pins()
	_clear_trouble_badges()
	_trouble_key = ""
	_trouble_ms = 0
	for d in _drift + _war_badges:
		(d["badge"] as Node).queue_free()
	_drift.clear()
	_war_badges.clear()
	_drift_key = ""
	_drift_fast_key = ""
	_war_key = ""
	_war_fast_key = ""
	if _war_lines:
		_war_lines.mesh = null
	if _land_lines:
		_land_lines.mesh = null
	_land_key = ""
	_land_serial_seen = -1
	_sites_farms_key = ""
	_sites_farms_ms = 0
	for d in _deposit_badges + _pass_badges:
		(d["badge"] as Node).queue_free()
	_deposit_badges.clear()
	_pass_badges.clear()
	_deposit_key = ""
	for place in _landmark_labels.values():
		if place.has("button") and is_instance_valid(place.button):
			place.button.queue_free()
		if place.has("mesh") and is_instance_valid(place.mesh):
			place.mesh.queue_free()
	_landmark_labels.clear()
	_preview_rp_ref = {}
	_preview_fast_key = ""
	pinned_focus = {}
	_season_state = {}
	_season_fast = false
	_season_eased = 1.0
	_fallow_year = -1
	_focus = {}
	_focus_key = ""
	if _focus_lines != null:
		_focus_lines.mesh = null
	_pinned_key = ""
	if _pinned_lines != null:
		_pinned_lines.mesh = null
	_sight_list.clear()
	_sight_points = PackedVector3Array()
	if _place_names != null:
		_place_names._clear()
	if glyphs != null:
		glyphs._drop_all()
	_mark_list = []
	_site_list.clear()
	_site_points.clear()
	_voice_key_seen = -1
	if trade:
		trade.clear()
		industry.clear()
	if crossings:
		crossings.clear()
	people_look.clear()
	if places:
		places.clear()
	village_sites.clear()
	main.sim.clear_village_sites()
	if town_activity:
		town_activity.clear()
	if scenery:
		scenery.clear()
	main.globe.set_marks([])


# The close-up patch's centre and reach: points placed on it match its detail.
func _known() -> Array:
	var sp: Dictionary = main.state.get("species", {})
	return [sp.get("direction", Vector3.UP), main.region_view.radius_km]


# One Continuous Zoom: the exaggeration things are placed for, which follows
# the drawn relief once a zoom settles (RegionView.placed_exaggeration).
func _exaggeration() -> float:
	return main.region_view.placed_exaggeration


# Everything placed on the ground is placed again at the next sync.
func _forget_placement() -> void:
	_placement_serial += 1
	_recurring_key = ""
	_recurring_layout = "invalid"
	_settle_key = ""
	_settle_base_key = ""
	_territory_key = ""
	_route_key = ""
	_route_fast_key = ""
	_route_base_key = ""
	_route_ms = 0
	_sites_key = ""
	_sites_fast_key = ""
	_marks_key = ""
	_marks_fast_key = ""
	_names_key = ""
	_preview_key = ""
	_preview_rp_ref = {}
	_preview_fast_key = ""
	_land_key = ""
	_drift_key = ""
	_drift_fast_key = ""
	_trouble_key = ""
	_trouble_ms = 0
	_war_key = ""
	_war_fast_key = ""
	trade.forget_layout()
	places.forget_layout()
	if town_activity:
		town_activity.forget_layout()


# The ground under it changed without a snapshot (the close-up view entered
# or left, its exaggeration settled, or its patch grew): place it all again
# now. While paused no snapshot comes to do it.
func replace() -> void:
	_forget_placement()
	if not main.state.is_empty():
		sync(main.state)


# Called with every snapshot.
func sync(state: Dictionary) -> void:
	if not state.get("locked", false):
		visible = false
		_overlay.visible = false
		_sync_planet_rivers()
		return
	if main.journey and main.journey.before_people():
		visible = false
		_overlay.visible = false
		_sync_rivers()   # worked out on the way, for when the first people come into view
		return
	visible = true
	apply_view_settings()
	# Sprint 10: reshaped ground moves what stands on it; place it all again.
	var land_serial: int = int(state.get("society", {}).get("land_serial", 0))
	if land_serial != _land_serial_seen:
		_land_serial_seen = land_serial
		_forget_placement()
	people_look.sync(state, main.sim)
	if not _look_bound and main.region_view != null:
		_look_bound = true
		main.region_view.set_people_look(people_look.people_look)
	var low_now: bool = main.region_view != null and main.region_view.low
	var river_moves := int(state.society.get("river_moves_made", 0))
	_land_tools_dirty = true
	if not low_now:
		_sync_rivers()
		# A paused world in orbit can survey the ground and close-view river
		# courses before the first descent. Leave displayed sites and farm
		# textures alone until normal sync.
		if state.paused and not main.journey.playing and _river_base_sphere_key == _base_sphere_key(state.society):
			if _site_prefetch < 0 and _site_prefetch_key != _river_geometry_key and not _farm_ready and village_sites.is_empty():
				_site_prefetch_key = _river_geometry_key
				_site_prefetch = WorkerThreadPool.add_task(main.sim.prefetch_land_sites, false, "survey settlement sites")
			elif _site_prefetch < 0:
				_prefetch_close_courses(state)
		_sites_pending = true
		_farms_pending = true
		var so_r: Dictionary = state.get("society", {})
		var place_key := "%.3f|%d|%d|%d|%d" % [_exaggeration(), river_moves, land_serial,
			state.get("grid_generation", 0), so_r.river_geometry_key]
		river_passage_key = hash([place_key, so_r.river_passage_key])
	else:
		_sync_rivers()
		_sync_sites_and_farms(state, land_serial, river_moves)
	_sync_settlements(state)
	_sync_peoples(state)
	_sync_territory(state)
	_sync_drift(state)
	_sync_war(state)
	_sync_routes(state)
	trade.sync(state)
	_season_state = state
	_sync_season(0.0)
	places.sync(state)
	_sync_trouble_badges(state)
	_sync_land_marks(state)
	_sync_landmark_labels(state)
	_sync_ground(state)
	_sync_old_sites(state)
	_sync_voices(state)
	_sync_recurring_voices(state)
	_sync_river_preview(state)
	_sync_land_tools(state)


func _join_site_prefetch() -> void:
	if _site_prefetch >= 0:
		WorkerThreadPool.wait_for_task_completion(_site_prefetch)
		_site_prefetch = -1


func _sync_sites_and_farms(state: Dictionary, land_serial: int, river_moves: int) -> void:
	_join_site_prefetch()
	# A home stands clear of the water as it is drawn, so its site waits for the rivers of this land.
	if _river_base_sphere_key != _base_sphere_key(state.get("society", {})):
		_rivers_pending = true
		_sites_pending = true
		return
	var paused_now: bool = state.get("paused", false)
	var so_sf: Dictionary = state.get("society", {})
	var key := "%d|%d|%d|%d|%d" % [land_serial, river_moves, int(so_sf.get("season", 0)),
		int(so_sf.get("group_count", 0)), places.clearance_serial if places != null else 0]
	var now_ms := Time.get_ticks_msec()
	if not paused_now and not _sites_pending and not _farms_pending and key == _sites_farms_key:
		return
	if not paused_now and not _sites_pending and not _farms_pending and _sites_farms_ms > 0 and now_ms - _sites_farms_ms < 1500:
		return
	_sites_farms_key = key
	_sites_farms_ms = now_ms
	_sites_pending = false
	_farms_pending = false
	if paused_now or village_sites.is_empty() or not _farm_ready:
		_finish_farms(true)
		_farm_needed = false
		_sites_requeue = false
		village_sites = main.sim.sync_land_sites(land_serial, river_moves)
		sync_farms()
		return
	if _farm_task >= 0:
		_sites_requeue = true
		_sites_req_land = land_serial
		_sites_req_rivers = river_moves
		_farm_needed = true
		return
	_start_sites_and_farms(land_serial, river_moves)


# (Time runs, so the fields spread to their new bounds little by little: `ease`.)
func _start_sites_and_farms(land_serial: int, river_moves: int) -> void:
	var sim_ref: SimCore = main.sim
	_farm_task_has_sites = true
	_farm_task = WorkerThreadPool.add_task(func():
		sim_ref.prepare_land_sites(land_serial, river_moves)
		sim_ref.prepare_farm_layout(true)
	, false, "land sites and farm layout")


func _finish_farms(discard: bool) -> void:
	if _farm_task < 0 or (not discard and not WorkerThreadPool.is_task_completed(_farm_task)):
		return
	WorkerThreadPool.wait_for_task_completion(_farm_task)
	_farm_task = -1
	var had_sites := _farm_task_has_sites
	_farm_task_has_sites = false
	if not discard and had_sites:
		village_sites = main.sim.commit_land_sites()
	if not discard and main.region_view != null and not village_sites.is_empty():
		var tf := Time.get_ticks_usec() if main.profiling else 0
		var tex: ImageTexture = main.sim.commit_farm_layout()
		if tex != null:
			_farm_ready = true
			main.region_view.set_farm_layout(tex)
		if main.profiling:
			main._prof("farm_commit", tf)
	if not discard and _sites_requeue:
		_sites_requeue = false
		_farm_needed = false
		_start_sites_and_farms(_sites_req_land, _sites_req_rivers)
	elif not discard and _farm_needed:
		_farm_needed = false
		sync_farms()


func sync_farms() -> void:
	if main.region_view == null or village_sites.is_empty():   # fields lie round homes that have their site
		return
	if not _farm_ready or (main.state.get("paused", false) and main.sim.fields_shown() == 1.0):   # what is spreading goes on to its end
		_finish_farms(true)
		_farm_needed = false
		var tex: ImageTexture = main.sim.sync_farm_layout()
		if tex != null:
			_farm_ready = true
			main.region_view.set_farm_layout(tex)
		return
	if _farm_task >= 0:
		_farm_needed = true
		return
	var sim_ref: SimCore = main.sim
	_farm_task = WorkerThreadPool.add_task(func(): sim_ref.prepare_farm_layout(true), false, "farm layout")


func _process(delta: float) -> void:
	_finish_courses(false)
	if not visible:
		if not main.state.get("locked", false) and main.state.get("has_planet", false):
			_frame_planet_rivers(delta)
		elif main.journey.playing:
			_finish_river_build(false)
			_update_river_window()
		return
	var t0 := Time.get_ticks_usec()
	if main.flat_map_active():
		_finish_river_build(false)
		_finish_farms(false)
		_finish_territory(false)
		main._prof("society_frame", t0)
		return
	_update_river_window()
	if main.region_view.low and not river_mask.is_empty() and not main.state.get("paused", true) and not UiMotion.reduced():
		_river_clock = fposmod(_river_clock + delta, TAU / (48.0 * 0.01))
		main.region_view.set_river_flow_time(_river_clock)
	_frame()
	main._prof("society_frame", t0)


var _close_fade := -1.0


# One Continuous Zoom: the close detail's lines (the routes on the land and the
# goods' routes) fade in over the first stretch below where the close detail
# comes on, so they don't appear all at once.
func _fade_close_lines() -> void:
	var fade := 1.0
	if main.region_view.close:
		fade = 1.0 - smoothstep(RegionView.CLOSE_IN * 0.6, RegionView.CLOSE_IN, main.rig.dist)
		fade *= smoothstep(0.0006, 0.006, main.rig.dist)
	if absf(fade - _close_fade) < 0.01:
		return
	_close_fade = fade
	_route_mat.set_shader_parameter("fade", fade)
	trade.set_fade(fade)


func _frame() -> void:
	_fade_close_lines()
	_finish_river_build(false)
	_finish_farms(false)
	if _site_prefetch >= 0 and WorkerThreadPool.is_task_completed(_site_prefetch):
		_join_site_prefetch()
		if main.region_view != null and not main.region_view.low and main.state.get("paused", false) and not main.journey.playing:
			_prefetch_close_courses(main.state)
	var shown: float = main.sim.fields_shown() if _farm_ready else 1.0   # the opening has people but no world yet
	if shown != _fields_shown:
		_fields_shown = shown
		RenderingServer.global_shader_parameter_set("u_fields_shown", shown)
	if rivers_behind() and _river_build_task < 0:
		_sync_rivers()   # the land changed again while they were worked out: a still world sends no other word of it
	if main.region_view != null and main.region_view.low and (_rivers_pending or _sites_pending or _farms_pending):
		if _rivers_pending:
			_sync_rivers()
		if _sites_pending or _farms_pending:
			var so_f: Dictionary = main.state.get("society", {})
			_sync_sites_and_farms(main.state, int(so_f.get("land_serial", 0)), int(so_f.get("river_moves_made", 0)))
	_finish_territory(false)
	_sync_marks()
	_move_traffic()
	_fade_voices()
	if main.region_view.close and Time.get_ticks_msec() - _recurring_focus_ms >= 500:
		_recurring_focus_ms = Time.get_ticks_msec()
		_sync_recurring_voices(main.state)  # follow the close-up pivot even while paused
	_age_pins()
	_breathe_war()
	_place_labels()
	_keep_lines_thin()
	_sync_season(get_process_delta_time())
	if main.weather_tool == 2 or _preview_key != "":
		_sync_river_preview(main.state)  # follows the armed tool, snapshot or not (cached by its key)
	var close_now: bool = main.region_view != null and main.region_view.close
	if _land_tools_dirty or main.weather_tool == main.SHAPE_TOOL or main.weather_tool == main.REVEAL_TOOL or main.weather_tool == main.PASS_TOOL or not _pass_badges.is_empty() or close_now != _land_tools_close:
		_sync_land_tools(main.state)


# --- Settlements ----------------------------------------------------------------------

func apply_quality() -> void:
	var rs := GraphicsQuality.range_scale()
	var pkm := _planet_km()
	if _settlement_mat != null and not is_equal_approx(pkm, _symbol_km):
		_symbol_km = pkm
		MapSymbols.apply(_settlement_mat, pkm)
		_far_towns_mat.set_shader_parameter("planet_km", pkm)
	if _marks_mat != null:
		_marks_mat.set_shader_parameter("planet_km", pkm)
		_marks_mat.set_shader_parameter("mark_handoff_km", Vector2(22.0, 42.0) * rs)
	if scenery:
		scenery.apply_quality()
	if places:
		places.apply_quality()
	if town_activity:
		town_activity.apply_quality()
	if trade:
		trade.apply_quality()


func set_shadow_altitude(altitude: float) -> void:
	if places:
		places.set_shadow_altitude(altitude)
	if scenery:
		scenery.set_shadow_altitude(altitude)


var _lit_sun := Vector3.INF
var _lit_dn := -1.0
var _lit_nl := -1.0
var _lit_mot := -1


func set_lighting(sun: Vector3, day_night: float, motion_on: bool) -> void:
	var night_lvl := 0.03 if main.globe.overlay == 0 else 0.3
	var mot_i := 1 if motion_on else 0
	if sun.distance_squared_to(_lit_sun) <= 1e-10 and absf(day_night - _lit_dn) <= 1e-5 \
			and absf(night_lvl - _lit_nl) <= 1e-5 and mot_i == _lit_mot:
		return
	_lit_sun = sun
	_lit_dn = day_night
	_lit_nl = night_lvl
	_lit_mot = mot_i
	for m in [_settlement_mat, _far_towns_mat, _territory_mat, _outline_mat, _war_mat, _route_mat, _marks_mat]:
		if m != null:
			m.set_shader_parameter("sun_dir", sun)
			m.set_shader_parameter("day_night", day_night)
	if _settlement_mat != null:
		_settlement_mat.set_shader_parameter("night_level", night_lvl)
	if _marks_mat != null:
		_marks_mat.set_shader_parameter("night_level", night_lvl)
	glyphs.set_lighting(sun, day_night, night_lvl)
	crossings.set_lighting(sun, day_night)
	trade.set_lighting(sun, day_night)
	if places:
		places.set_lighting(sun, day_night, night_lvl)
	if _route_mat != null:
		_route_mat.set_shader_parameter("motion_on", 1.0 if motion_on else 0.0)


func _shader_mesh_instance(node_name: String, mat: ShaderMaterial) -> MeshInstance3D:
	var inst := MeshInstance3D.new()
	inst.name = node_name
	inst.material_override = mat
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


# A cartographic locator. The only buildings are the actual models.
func _build_settlement_mesh() -> ArrayMesh:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([
		Vector3(-1, 0, -1), Vector3(1, 0, -1), Vector3(1, 0, 1),
		Vector3(-1, 0, -1), Vector3(1, 0, 1), Vector3(-1, 0, 1)])
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# A village's place as drawn (sprint 14: its models stand on a river's bank, off the water).
func village_site(g: Dictionary) -> Vector3:
	return village_sites.get(int(g["id"]), village_direction(g))


# A band has no town square. Use the same accepted shelter for the visit,
# the locator and close picking, without moving the simulation's district.
func visit_site(g: Dictionary) -> Vector3:
	return places.camp_sites[g.id].dir if places and places.camp_sites.has(g.id) else village_site(g)


func _sync_settlements(state: Dictionary) -> void:
	var so: Dictionary = state.society
	var close: bool = main.region_view.close
	var settled_rev: int = main.region_view.terrain_revision if (close and main.region_view.is_settled()) else 0
	var base_key := "%s|%.3f|%d|%d" % [str(close), _exaggeration(), people_look.serial, settled_rev]
	var key := "%s|%d" % [base_key, so.group_count]
	var now_ms := Time.get_ticks_msec()
	if key == _settle_key and not state.paused and now_ms - _settle_ms < 250:
		return
	if base_key == _settle_base_key and not state.paused and now_ms - _settle_ms < 500:
		return
	_settle_key = key
	_settle_base_key = base_key
	_settle_ms = now_ms
	if not is_equal_approx(_planet_km(), _symbol_km):
		apply_quality()   # a planet of another size: the symbols' near fades are in planet radii
	var known := _known()
	var colours := people_look.cluster_colour_arrays()
	# Per-leaf tile identity is tracked directly inside SimCore.sync_settlements_full,
	# so omitting terrain_revision keeps unaffected settlements cached during streaming.
	var settle_place_key := "%d|%d|%.4f|%s" % [_placement_serial, int(state.get("grid_generation", 0)),
		_exaggeration(), str(close)]
	var tex: ImageTexture = main.sim.sync_settlements_full(_settlements.multimesh, _cluster_tex,
		known[0], known[1], _exaggeration(), close, settle_place_key, people_look.serial,
		colours[0], colours[1], colours[2])
	if tex != _cluster_tex:
		_cluster_tex = tex
		_settlement_mat.set_shader_parameter("cluster_look", tex)
		_far_towns_mat.set_shader_parameter("cluster_look", tex)
	_lands.multimesh.instance_count = 0


# Sprint 13: the society's season (0, 1 and 2 grow, the harvest ends 2, 3 is
# lean), with how far into it, for the crops and the leaves the models show.
const SEASONS_SHOWN_TO := 0.5     # years a second: at a season a second each still shows, at a year a second none does
const SEASONS_CALM_TO := 0.1      # with Reduce flashes: at a week a second a year takes most of a minute, at a season a second four seconds
const STEADY_SEASON := 1.4        # of 0 to 4: the crop ripening, the trees in full leaf
const SEASON_TINT_FROM := 0.1     # above this (a week a second) the year only tints the land, between
const SEASON_TINT := 0.42         # this much greener and riper than the steady look
const SEASON_EASE_S := 1.5
var _season_state := {}
var _season_fast := false         # the steady look, or the season as it is
var _season_eased := 1.0          # how far the land has gone over to that
var _season_tint := 0.0           # how far the year still tints the steady look
var _season_year := -1
var _fallow_year := -1
var _season_shown := Vector2(-1.0, -1.0)


# At a week a second and slower the land shows the season it is. At a season a second a whole year passes in four
# seconds: bare earth, crop and stubble would sweep over the country in turn, and hide what the years change. The
# year is then a gentle tint, greener toward spring and riper toward harvest. Faster than SEASONS_SHOWN_TO it would
# flicker, and the land eases to one steady look. It returns to the season it is once time slows or stops. Each way it
# starts from the season on the screen: the first fast snapshot can already be most of a year further on.
func _sync_season(delta: float) -> void:
	var state := _season_state
	if state.is_empty():
		return
	var so: Dictionary = state.get("society", {})
	var span := float(so.get("season_years", 0.25))
	var into := clampf((float(state.get("era_years", 0.0)) - float(so.get("season_start_years", 0.0))) / maxf(span, 1e-6), 0.0, 0.999)
	var season := float(int(so.get("season", 0)) % 4) + into
	var speed: float = 0.0 if state.get("paused", true) else main.speed_years_per_second()
	var fast := speed > SEASON_TINT_FROM
	var tinted := fast and speed <= (SEASONS_CALM_TO if Game.settings.reduce_flashes else SEASONS_SHOWN_TO)
	_season_tint = move_toward(_season_tint, SEASON_TINT if tinted else 0.0, delta * SEASON_TINT / SEASON_EASE_S)
	if fast != _season_fast:
		_season_fast = fast
		_season_eased = 0.0
	if fast:
		season = STEADY_SEASON + _season_tint * sin((season - STEADY_SEASON) * TAU / 4.0)
	var before := smoothstep(0.0, 1.0, _season_eased)
	_season_eased = move_toward(_season_eased, 1.0, delta / SEASON_EASE_S)
	if _season_eased < 1.0 and _season_shown.x >= 0.0:
		var step := (smoothstep(0.0, 1.0, _season_eased) - before) / (1.0 - before)
		season = fposmod(_season_shown.x + wrapf(season - _season_shown.x, -2.0, 2.0) * step, 4.0)   # the shorter way round the year
	# The fallow plots change places with the year, and rest where they are while the land is steady.
	var year := int(so.get("season", 0)) >> 2
	if year != _season_year:
		_season_year = year
		if (not fast and _season_eased >= 1.0) or _fallow_year < 0:
			_fallow_year = year
	var shown := Vector2(season, _fallow_year)
	if delta > 0.0 and shown == _season_shown:   # each snapshot sends it anyway, for materials made since
		return
	_season_shown = shown
	for m in SceneryAssets.all_materials():
		m.set_shader_parameter("society_season", season)
	main.region_view.set_society_season(season, _fallow_year)


# Where a village stands: its district's centre, or, above the flood line
# (sprint 8), part of the way toward its higher side.
static func village_direction(g: Dictionary) -> Vector3:
	var at: Vector3 = g["direction"]
	var up: Vector3 = g.get("uphill_direction", Vector3.ZERO)
	if not g.get("above_flood", false) or up == Vector3.ZERO:
		return at
	return at.slerp(up, VILLAGE_SHIFT)


static func settlement_colour(g: Dictionary) -> Color:
	var c := Color(0.98, 0.76, 0.38) if g.get("farming", false) else Color(0.80, 0.74, 0.58)
	var food: float = g.get("food_year", 1.0)
	if float(g.get("hunger", 0.0)) > 0.1:
		c = Color(0.92, 0.22, 0.16)
	elif food < 0.95:
		c = Color(1.0, 0.48, 0.12)
	return c


# --- Rivers (close up) ---------------------------------------------------------------------

func _finish_river_gpu(discard: bool) -> void:
	if _river_gpu_task < 0:
		return
	if not discard and not WorkerThreadPool.is_task_completed(_river_gpu_task):
		return
	WorkerThreadPool.wait_for_task_completion(_river_gpu_task)
	_river_gpu_task = -1
	var box: Dictionary = _river_gpu_box[0] if not _river_gpu_box.is_empty() else {}
	# The local keeps the images alive through upload. Release the worker's
	# references on every join, including stale and discarded windows.
	_river_gpu_box = []
	if not discard and not box.is_empty() and int(box.get("serial", -1)) == _river_gpu_serial:
		river_mask.apply_prepared_gpu_data(box["data"])
		main.region_view.set_river_mask(river_mask)


func _update_river_window() -> void:
	_finish_river_gpu(false)
	var ahead: Array = main.region_view.ahead
	if not _has_river_segments or not river_mask.has_global:
		return
	# Ordinary camera flights have no cinematic lookahead. Prepare the landing
	# window while high, once the target is inside its normal coverage margin.
	var landing: bool = not main.region_view.low and ahead.is_empty()
	if landing and (not main.rig.flying() or main.rig.destination_dist() >= RegionView.CLOSE_IN):
		return
	var pkm := _planet_km()
	# A flight says where it will be: the rivers there are laid out while it is on its way, and nothing waits for
	# them. (Coming down far from the last ones stopped the picture for up to a quarter of a second, twice.)
	var centre: Vector3 = main.rig.target
	if landing:
		centre = main.rig.destination()
		if centre.angle_to(main.rig.target) * pkm > GPU_RIVER_WINDOW_KM * 0.75:
			return
	for v: Dictionary in ahead:
		centre = v["target"]
		if float(v["dist"]) < GPU_RIVER_LOW:
			break
	var dist_km: float = centre.angle_to(river_mask.gpu_center) * pkm
	if dist_km > GPU_RIVER_WINDOW_KM * 0.75 and ahead.is_empty() and not landing:
		_finish_river_gpu(true)
		river_mask.apply_prepared_gpu_data(main.sim.prepare_river_gpu_window(
			main.rig.target, pkm, GPU_RIVER_WINDOW_KM))
		main.region_view.set_river_mask(river_mask)
	elif _river_gpu_task < 0 and dist_km > GPU_RIVER_RECENTER_KM:
		var req_serial := _river_gpu_serial
		var sim_ref: SimCore = main.sim
		var result_box := [{}]
		_river_gpu_box = result_box
		_river_gpu_task = WorkerThreadPool.add_task(func():
			result_box[0] = {"serial": req_serial, "data": sim_ref.prepare_river_gpu_window(
				centre, pkm, GPU_RIVER_WINDOW_KM)}
		, false, "river mask window")


func _finish_river_build(discard: bool) -> void:
	if _river_build_task < 0:
		return
	if not discard and not WorkerThreadPool.is_task_completed(_river_build_task):
		return
	WorkerThreadPool.wait_for_task_completion(_river_build_task)
	_river_build_task = -1
	var box: Dictionary = _river_build_box[0] if not _river_build_box.is_empty() else {}
	_river_build_box = []
	if discard or box.is_empty() or int(box.get("geo_serial", -1)) != _river_build_serial:
		return
	_finish_river_gpu(true)
	_river_geometry_key = str(box["sphere_key"])
	_river_base_sphere_key = str(box["base_sphere_key"])
	_river_place_key = str(box["place_key"])
	_rivers_ms = Time.get_ticks_msec()
	_river_reaches = box["rivers"]
	_river_indices = box["indices"]
	_mask_serial += 1
	river_geometry_serial = int(box["geo_serial"])
	_river_gpu_serial += 1
	var built: Dictionary = box["built"]
	_has_river_segments = bool(built.get("has_segments", false))
	var mask := RiverMask.new()
	mask.serial = _mask_serial
	mask.has_global = true
	mask.apply_prepared_gpu_data(built.get("gpu", {}))
	mask.chart = box["chart"]
	river_mask = mask
	main.region_view.set_river_mask(mask)
	_courses = box["courses"]
	_river_colour_key = ""
	if main.region_view != null and main.region_view.low:
		_update_river_window()
		_sync_river_colour()


# What each reach carries (its water, its banks' people), sent to the terrain when it changes.
func _sync_river_colour() -> void:
	var so: Dictionary = main.state.get("society", {}) if main.state.get("locked", false) else main.state.get("shaping", {})
	_river_reaches["populated"] = so.get("river_populated", PackedByteArray())
	var colour_key := str(so.get("river_colour_key", ""))
	if int(so.get("river_count", 0)) > 0 and colour_key != _river_colour_key:
		_river_colour_key = colour_key
		_river_state_texture = main.sim.sync_river_state_texture(_river_state_texture)
		main.region_view.set_river_state(_river_state_texture)


# Part 1: the rivers the planet's rain feeds (sim/planet_water.h), drawn by the
# terrain as in Part 2. The simulation surveys them beside itself after each
# change; the new courses are worked out on a worker and put in when ready.
func _sync_planet_rivers() -> void:
	_finish_river_build(false)
	var water: Dictionary = main.state.get("shaping", {})
	if not water.get("water_ready", false) or main.state.get("busy", false):
		return
	var base_sphere_key := "shaping|%d|%d" % [main.state.get("planet_serial", 0), main.state.get("grid_generation", 0)]
	var courses_key := "%s|%d" % [base_sphere_key, water.river_geometry_key]
	var sphere_key := "%s|%d" % [courses_key, water.river_passage_key]
	river_passage_key = hash([sphere_key])
	if sphere_key == _river_geometry_key or _river_build_task >= 0:
		return
	# A river's size drifts with the climate; its course changes with the land.
	var now_ms := Time.get_ticks_msec()
	if now_ms - _rivers_ms < (300 if not _river_geometry_key.begins_with(courses_key + "|") else 6000) and _rivers_ms > 0:
		return
	_river_next_serial = maxi(_river_next_serial, river_geometry_serial) + 1
	var geo_serial := _river_next_serial
	var pkm := _planet_km()
	var cam_target: Vector3 = main.rig.target
	var sim_ref: SimCore = main.sim
	var result_box := [{}]
	_river_build_serial = geo_serial
	_river_build_box = result_box
	_river_build_task = WorkerThreadPool.add_task(func():
		var built: Dictionary = sim_ref.build_river_geometry(geo_serial, pkm, cam_target, GPU_RIVER_WINDOW_KM)
		result_box[0] = {
			"geo_serial": geo_serial,
			"sphere_key": sphere_key,
			"base_sphere_key": base_sphere_key,
			"place_key": "",
			"rivers": {},
			"indices": {},
			"built": built,
			"chart": sim_ref.basin_map(),
			"courses": [],
		}
	, false, "planet river geometry")


# Whether the rivers drawn, and the valleys they cut, are still those of the land as it was.
func planet_rivers_behind() -> bool:
	var water: Dictionary = main.state.get("shaping", {})
	return not water.get("water_ready", false) or _river_build_task >= 0 or not _river_geometry_key.begins_with(
		"shaping|%d|%d|%d|" % [main.state.get("planet_serial", 0), main.state.get("grid_generation", 0), water.get("river_geometry_key", 0)])


func _frame_planet_rivers(delta: float) -> void:
	if _river_build_task >= 0:
		_finish_river_build(false)
		if _river_build_task < 0:
			_sync_planet_rivers()  # the land may have changed again meanwhile
	elif planet_rivers_behind():
		_sync_planet_rivers()  # asked too soon after the last: a still world sends no other word of it
	_update_river_window()
	if main.region_view.low and river_mask.has_global:
		_sync_river_colour()  # the camera may have come down since the rivers were surveyed
	if main.region_view.low and not river_mask.is_empty() and not UiMotion.reduced():
		_river_clock = fposmod(_river_clock + delta, TAU / (48.0 * 0.01))
		main.region_view.set_river_flow_time(_river_clock)


# Whether the rivers drawn are still those of the land before the last change to it.
func rivers_behind() -> bool:
	return _river_base_sphere_key != "" and _river_base_sphere_key != _base_sphere_key(main.state.get("society", {}))


func _base_sphere_key(so: Dictionary) -> String:
	return "%d|%d|%d" % [so.get("river_moves_made", 0), so.get("land_serial", 0), main.state.get("grid_generation", 0)]


func _sync_rivers() -> void:
	_finish_river_build(false)
	_rivers_pending = false
	var known: Array = _known()
	var so: Dictionary = main.state.get("society", {})
	var base_sphere_key := _base_sphere_key(so)
	var sphere_key := "%s|%d" % [base_sphere_key, so.river_geometry_key]
	var exag := _exaggeration()
	var place_key := "%.3f|%s" % [exag, sphere_key]
	river_passage_key = hash([place_key, so.river_passage_key])
	var paused_now: bool = main.state.get("paused", false)
	var now_ms := Time.get_ticks_msec()
	if sphere_key != _river_geometry_key:
		# The first rivers of a world come with it. Changed ones are worked out on a worker, and those drawn stay till then.
		var generation := int(main.state.get("grid_generation", 0))
		var sync_required: bool = not main.journey.playing and (_river_geometry_key == "" or generation != _river_generation)
		if not paused_now and _rivers_ms > 0 and base_sphere_key == _river_base_sphere_key and now_ms - _rivers_ms < 2000:
			pass
		elif sync_required:
			_finish_river_build(true)
			_finish_river_gpu(true)
			_river_geometry_key = sphere_key
			_river_base_sphere_key = base_sphere_key
			_river_generation = generation
			_rivers_ms = now_ms
			var r: Dictionary = main.sim.get_rivers()
			_river_reaches = r
			_river_indices.clear()
			for i in r.from.size():
				_river_indices[r.from[i]] = i
			_mask_serial += 1
			_river_next_serial = maxi(_river_next_serial, river_geometry_serial) + 1
			river_geometry_serial = _river_next_serial
			_river_gpu_serial += 1
			var pkm := _planet_km()
			var built: Dictionary = main.sim.build_river_geometry(
				river_geometry_serial, pkm, main.rig.target, GPU_RIVER_WINDOW_KM)
			_has_river_segments = bool(built.get("has_segments", false))
			var mask := RiverMask.new()
			mask.serial = _mask_serial
			mask.has_global = true
			mask.apply_prepared_gpu_data(built.get("gpu", {}))
			river_mask = mask
			main.region_view.set_river_mask(mask)
			_river_place_key = ""
			_river_colour_key = ""
		elif _river_build_task < 0:
			_river_next_serial = maxi(_river_next_serial, river_geometry_serial) + 1
			var req_geo_serial := _river_next_serial
			var req_passage_key := river_passage_key
			var pkm := _planet_km()
			var lift := RIVER_LIFT_M * exag / (pkm * 1000.0)
			var cam_target: Vector3 = main.rig.target
			var known_center: Vector3 = known[0]
			var known_radius: float = float(known[1])
			var sim_ref: SimCore = main.sim
			var result_box := [{}]
			_river_build_serial = req_geo_serial
			_river_build_box = result_box
			_river_build_task = WorkerThreadPool.add_task(func():
				var r: Dictionary = sim_ref.get_rivers()
				var built: Dictionary = sim_ref.build_river_geometry(req_geo_serial, pkm, cam_target, GPU_RIVER_WINDOW_KM)
				var courses: Array = sim_ref.project_river_courses(
					req_geo_serial, req_passage_key, known_center, known_radius, exag, lift)
				var indices := {}
				var from_arr: PackedVector3Array = r.get("from", PackedVector3Array())
				for i in from_arr.size():
					indices[from_arr[i]] = i
				result_box[0] = {
					"geo_serial": req_geo_serial,
					"sphere_key": sphere_key,
					"base_sphere_key": base_sphere_key,
					"place_key": place_key,
					"rivers": r,
					"indices": indices,
					"built": built,
					"chart": sim_ref.basin_map(),
					"courses": courses,
				}
			, false, "river geometry build")
	# The globe uses the sphere mask and its atlas. Projecting all the
	# boat and highlight paths for each change in orbital relief blocks
	# zooming. Resolve them once on entering the close band, even if paused.
	if not main.region_view.low:
		_rivers_pending = true
		_finish_river_gpu(false)
		return
	if place_key != _river_place_key and sphere_key == _river_geometry_key:
		var wait_courses: bool = paused_now and not main.journey.playing
		_finish_courses(wait_courses)
		if place_key != _river_place_key:
			_ask_courses(place_key, known, exag)
			if wait_courses:
				_finish_courses(true)
	_update_river_window()
	_river_reaches["populated"] = so.river_populated
	var colour_key := str(so.river_colour_key)
	if so.river_count == 0 or colour_key == _river_colour_key:
		return
	_river_colour_key = colour_key
	_river_state_texture = main.sim.sync_river_state_texture(_river_state_texture)
	main.region_view.set_river_state(_river_state_texture)


func _prefetch_close_courses(state: Dictionary) -> void:
	if _courses_task >= 0 or _river_geometry_key == "":
		return
	var so: Dictionary = state.get("society", {})
	var sphere_key := "%s|%d" % [_base_sphere_key(so), so.river_geometry_key]
	if sphere_key != _river_geometry_key:
		return
	var close_place_key := "%.3f|%s" % [RegionView.EXAGGERATION, sphere_key]
	if close_place_key == _river_place_key:
		return
	var close_passage_key := hash([close_place_key, so.river_passage_key])
	_ask_courses(close_place_key, _known(), RegionView.EXAGGERATION, close_passage_key)


# Every river's course laid on the land as it is drawn now, about a third of a second of work. The view
# waits for it, but a flight does not: nothing sails before the people are there.
func _ask_courses(place_key: String, known: Array, exag: float, passage := -1) -> void:
	if _courses_task >= 0:
		return
	var sim: SimCore = main.sim
	var geometry := river_geometry_serial
	var use_passage := river_passage_key if passage < 0 else passage
	var lift := RIVER_LIFT_M * exag / (_planet_km() * 1000.0)
	var box := [{}]
	_courses_box = box
	_courses_task = WorkerThreadPool.add_task(func():
		box[0] = {"place_key": place_key, "geometry": geometry,
			"courses": sim.project_river_courses(geometry, use_passage, known[0], known[1], exag, lift)}
	, true, "river courses")


func _finish_courses(wait: bool) -> void:
	if _courses_task < 0 or (not wait and not WorkerThreadPool.is_task_completed(_courses_task)):
		return
	WorkerThreadPool.wait_for_task_completion(_courses_task)
	_courses_task = -1
	var done: Dictionary = _courses_box[0]
	_courses_box = []
	if int(done["geometry"]) == river_geometry_serial:
		_river_place_key = done["place_key"]
		_courses = done["courses"]


# The channel's width in km for a normal year's flow in km3: hydraulic geometry, about 4.6 times
# the square root of the discharge in m3/s. A 50 m3/s river is 30 m across, a 15,000 m3/s one
# (the biggest on seed 1) about 530 m, and the planet's largest nearly a kilometre. From far
# out the shader draws every river at least a couple of pixels wide.
static func river_width_km(flow_km3: float) -> float:
	return 0.024 * sqrt(maxf(flow_km3, 1.5))


static func _chaikin(pts: PackedVector3Array) -> PackedVector3Array:
	if pts.size() < 3:
		return pts
	var out := PackedVector3Array([pts[0]])
	for k in pts.size() - 1:
		var a := pts[k]
		var b := pts[k + 1]
		out.append(a.lerp(b, 0.25).normalized())
		out.append(a.lerp(b, 0.75).normalized())
	out.append(pts[pts.size() - 1])
	return out


# --- Town trouble ------------------------------------------------------------------------

func town_troubles(so: Dictionary) -> Dictionary:
	var problems := {}
	for problem in so.get("problems", []):
		if int(problem["stage"]) in [1, 2] and int(problem.get("quiet", 0)) == 0:
			problems[int(problem["id"])] = problem
	var towns := {}
	var groups: Array = so.groups if so.has("groups") else main.sim.get_trouble_groups()
	for group in groups:
		var problem: Dictionary = problems.get(int(group.get("problem", -1)), {})
		var stage := int(group.get("trouble_stage", 0))
		if problem.is_empty() or stage not in [1, 2] or (stage == 1 and main.observing()):   # a watcher's map marks hunger, not warnings of it
			continue
		towns[int(group["id"])] = {"group": group, "problem": problem, "stage": stage}
	return towns


func _clear_trouble_badges() -> void:
	for badge in _trouble_badges.values():
		(badge["button"] as Button).queue_free()
	_trouble_badges.clear()
	_unclustered_troubles.clear()
	for c in _cluster_badges:
		(c["button"] as Button).queue_free()
	_cluster_badges.clear()
	_cluster_zoom_key = ""


func _sync_trouble_badges(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	if not so.has("groups") and so.has("trouble_key"):
		var tkey := "%d|%s|%.3f|%d" % [int(so["trouble_key"]), str(main.region_view.close), _exaggeration(), village_sites.size()]
		if tkey == _trouble_key:
			return
		var now_ms := Time.get_ticks_msec()
		if _trouble_key != "" and not state.get("paused", false) and now_ms - _trouble_ms < 250:
			return
		_trouble_ms = now_ms
		_trouble_key = tkey
	var troubles := town_troubles(so)
	for id in _trouble_badges.keys():
		if not troubles.has(id):
			(_trouble_badges[id]["button"] as Button).queue_free()
			_trouble_badges.erase(id)
	if troubles.is_empty():
		_unclustered_troubles.clear()
		_cluster_zoom_key = ""
		for c in _cluster_badges:
			c["active"] = false
			(c["button"] as Button).visible = false
		return
	# Use the shifted village sites PlacesView just placed, including those on a river bank.
	var dirs := PackedVector3Array()
	for trouble in troubles.values():
		dirs.append(village_site(trouble["group"]))
	var known := _known()
	var anchors: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), main.region_view.close)
	var index := 0
	for id in troubles:
		var trouble: Dictionary = troubles[id]
		var g: Dictionary = trouble["group"]
		var problem: Dictionary = trouble["problem"]
		var icon: String = ["sun", "river", "cold", "people"][clampi(int(problem["kind"]), 0, 3)]
		var crisis: bool = trouble["stage"] == 2
		var colour := HUNGER_MARK if crisis else UiTheme.WARN
		var title := "%s · %s · %s" % [Game.sentence(String(g["place"])),
			"Hunger" if crisis else "Warning", String(problem["kind_name"]).capitalize()]
		var lines: Array = [String(problem["cause"]),
			"Food for %s" % Part2Hud.months(float(g["food_year"]))]
		var advice := String(problem.get("advice", ""))
		if advice != "" and main.can_shape():
			lines.append(advice)
		if not _trouble_badges.has(id):
			var button := UiIcons.button(icon, "", _inspect_trouble.bind(id), "", 12.0)
			button.custom_minimum_size = Vector2(20, 20)
			var focus := StyleBoxFlat.new()
			focus.draw_center = false
			focus.border_color = UiTheme.TEXT
			focus.set_border_width_all(2)
			focus.set_corner_radius_all(8)
			button.add_theme_stylebox_override("focus", focus)
			button.focus_mode = Control.FOCUS_ALL
			button.set_meta("pin", true)
			_overlay.add_child(button)
			_trouble_badges[id] = {"button": button}
		var badge: Dictionary = _trouble_badges[id]
		var button: Button = badge["button"]
		if not badge.has("styled") or bool(badge.get("crisis", false)) != crisis:
			_style_trouble_pip(button, crisis, colour)
			badge["styled"] = true
			badge["size"] = Vector2(20, 20)
		var glyph_col := Color(1.0, 0.66, 0.56) if crisis else Color(1.0, 0.84, 0.42)
		var glyph: UiIcons.IconView = button.get_meta("icon")
		if glyph.kind != icon or glyph.colour != glyph_col:
			glyph.set_kind(icon, glyph_col)
		var desc := "\n".join(lines)
		if button.accessibility_name != title:
			button.accessibility_name = title
		if button.accessibility_description != desc:
			button.accessibility_description = desc
		var at := anchors[index] if index < anchors.size() else dirs[index]
		badge["anchor"] = at + at.normalized() * (0.55 / _planet_km() if main.region_view.close else 0.0)
		badge["dir"] = dirs[index].normalized()
		badge["icon"] = icon
		badge["crisis"] = crisis
		badge["people"] = float(g.get("population", 0.0))
		badge["group"] = g
		badge["place"] = String(g.get("place", ""))
		badge["cause"] = String(problem.get("cause", ""))
		badge["followed"] = main.follows(1, int(id))
		badge["info"] = {"icon": icon, "colour": colour, "title": title, "lines": lines}
		index += 1
	_cluster_zoom_key = ""  # force regional clusters to refresh on next placement


# Compact, shape-coded corner pip for active settlement troubles so the map avoids heavy black
# boxes while preserving non-colour-only cues: soft circle for Warning, sharper framed square-emblem
# for Crisis, paired with the distinct cause icon (sun, river, cold, people).
static func _style_trouble_pip(b: Button, crisis: bool, colour: Color) -> void:
	var base := StyleBoxFlat.new()
	base.bg_color = Color(0.14, 0.04, 0.04, 0.80) if crisis else Color(0.07, 0.06, 0.05, 0.64)
	base.border_color = Color(colour, 0.94 if crisis else 0.80)
	base.set_border_width_all(2 if crisis else 1)
	base.set_corner_radius_all(3 if crisis else 10)
	base.set_content_margin_all(3)
	var hover: StyleBoxFlat = base.duplicate()
	hover.bg_color = Color(0.22, 0.07, 0.06, 0.94) if crisis else Color(0.14, 0.11, 0.08, 0.88)
	hover.border_color = colour
	for st in ["normal", "disabled"]:
		b.add_theme_stylebox_override(st, base)
	b.add_theme_stylebox_override("hover", hover)
	b.add_theme_stylebox_override("pressed", hover)
	if b.get_child_count() > 0:
		var row := b.get_child(0) as Control
		if row != null:
			row.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 2)
	b.custom_minimum_size = Vector2(20, 20)


# Compact translucent pill for regional trouble clusters in mid-zoom transitions.
static func _style_cluster_pill(b: Button, crisis: bool, colour: Color) -> void:
	var base := StyleBoxFlat.new()
	base.bg_color = Color(0.13, 0.04, 0.04, 0.76) if crisis else Color(0.07, 0.06, 0.05, 0.66)
	base.border_color = Color(colour, 0.85 if crisis else 0.68)
	base.set_border_width_all(2 if crisis else 1)
	base.set_corner_radius_all(4 if crisis else 11)
	base.content_margin_left = 6
	base.content_margin_right = 7
	base.content_margin_top = 2
	base.content_margin_bottom = 2
	var hover: StyleBoxFlat = base.duplicate()
	hover.bg_color = Color(0.20, 0.07, 0.06, 0.92) if crisis else Color(0.13, 0.10, 0.08, 0.88)
	hover.border_color = colour
	for st in ["normal", "focus", "disabled"]:
		b.add_theme_stylebox_override(st, base)
	b.add_theme_stylebox_override("hover", hover)
	b.add_theme_stylebox_override("pressed", hover)


func _inspect_trouble(id: int) -> void:
	main.ui.shell.select_place(id)   # its page says what is wrong and what can be done


func _inspect_cluster(idx: int) -> void:
	if idx >= 0 and idx < _cluster_badges.size():
		var c: Dictionary = _cluster_badges[idx]
		main.ui.part2.inspect_trouble(c["button"], c["info"])


# News That Scales: gather nearby trouble badges into regional signs when
# zoomed out, and split them back into individual place badges as the camera
# comes closer. Followed places always stay visible on their own.
func _update_trouble_clusters() -> void:
	var dist: float = main.rig.dist if main.rig else 0.0
	var close: bool = main.region_view.close or dist < 0.08
	var zkey := "close" if close else "%d|%d" % [roundi(dist * 25.0), _trouble_badges.size()]
	if zkey == _cluster_zoom_key:
		return
	_cluster_zoom_key = zkey
	for b in _trouble_badges.values():
		b["clustered"] = false
	for c in _cluster_badges:
		c["active"] = false
		(c["button"] as Button).visible = false
	if close or _trouble_badges.size() < 2:
		_unclustered_troubles = _trouble_badges.values()
		return
	var merge_rad := clampf(dist * 0.14, 0.012, 0.22)
	var min_dot := cos(merge_rad)
	var ids: Array = _trouble_badges.keys()
	ids.sort_custom(func(a, b):
		var ca := bool(_trouble_badges[a].get("crisis", false))
		var cb := bool(_trouble_badges[b].get("crisis", false))
		if ca != cb:
			return ca
		return int(a) < int(b))
	var clusters := []  # Array of {dir, members: Array[Dictionary]}
	for id in ids:
		var badge: Dictionary = _trouble_badges[id]
		if bool(badge.get("followed", false)):
			continue  # followed places always stand out on their own
		var d: Vector3 = badge.get("dir", Vector3.UP)
		var joined := false
		for cl in clusters:
			if d.dot(cl["dir"]) >= min_dot:
				cl["members"].append(badge)
				joined = true
				break
		if not joined:
			clusters.append({"dir": d, "members": [badge]})
	var ci := 0
	for cl in clusters:
		var members: Array = cl["members"]
		if members.size() < 2:
			continue
		var sum_anchor := Vector3.ZERO
		var total_people := 0.0
		var crises := 0
		var warnings := 0
		var icon_counts := {}
		var sample_places: Array = []
		var worst_cause := ""
		for m in members:
			m["clustered"] = true
			var w := maxf(1.0, float(m.get("people", 1.0)))
			sum_anchor += (m["anchor"] as Vector3) * w
			total_people += float(m.get("people", 0.0))
			if bool(m.get("crisis", false)):
				crises += 1
				if worst_cause == "":
					worst_cause = String(m.get("cause", ""))
			else:
				warnings += 1
			var ic := String(m.get("icon", "sun"))
			icon_counts[ic] = int(icon_counts.get(ic, 0)) + 1
			if sample_places.size() < 3:
				sample_places.append(Game.sentence(String(m.get("place", ""))))
		if worst_cause == "" and not members.is_empty():
			worst_cause = String(members[0].get("cause", ""))
		var top_icon := "sun"
		var top_n := -1
		for ic in icon_counts:
			if int(icon_counts[ic]) > top_n:
				top_n = int(icon_counts[ic])
				top_icon = ic
		var any_crisis := crises > 0
		var colour := HUNGER_MARK if any_crisis else UiTheme.WARN
		var count_str := str(members.size())
		var title := "Regional trouble · %d places · %s" % [members.size(), "Hunger" if any_crisis else "Warning"]
		var breakdown := []
		if crises > 0:
			breakdown.append("%d in hunger" % crises)
		if warnings > 0:
			breakdown.append("%d warned" % warnings)
		var lines: Array = [
			"%s (%s people)" % [", ".join(breakdown), Part2Hud.short_number(total_people)],
			worst_cause,
			"Including: " + ", ".join(sample_places),
			"Zoom in to see each place.",
		]
		while _cluster_badges.size() <= ci:
			var idx := _cluster_badges.size()
			var button := UiIcons.button(top_icon, "", _inspect_cluster.bind(idx), count_str, 13.0)
			button.focus_mode = Control.FOCUS_ALL
			button.set_meta("pin", true)
			_overlay.add_child(button)
			_cluster_badges.append({"button": button})
		var cb: Dictionary = _cluster_badges[ci]
		var button: Button = cb["button"]
		_style_cluster_pill(button, any_crisis, colour)
		var glyph: UiIcons.IconView = button.get_meta("icon")
		if glyph.kind != top_icon or glyph.colour != colour:
			glyph.set_kind(top_icon, colour)
		var lbl: Label = (button.get_child(0) as HBoxContainer).get_child(1)
		lbl.text = count_str
		lbl.add_theme_font_size_override("font_size", 12)
		lbl.add_theme_color_override("font_color", colour)
		button.custom_minimum_size = Vector2(36, 22)
		cb["size"] = Vector2.ZERO
		button.accessibility_name = title
		button.accessibility_description = "\n".join(lines)
		cb["anchor"] = sum_anchor / maxf(1.0, total_people) if total_people > 0.0 else (members[0]["anchor"] as Vector3)
		cb["info"] = {"icon": top_icon, "colour": colour, "title": title, "lines": lines}
		cb["active"] = true
		ci += 1
	for j in range(ci, _cluster_badges.size()):
		_cluster_badges[j]["active"] = false
		(_cluster_badges[j]["button"] as Button).visible = false
	_unclustered_troubles.clear()
	for b in _trouble_badges.values():
		if bool(b.get("clustered", false)):
			var btn: Button = b["button"]
			if btn.visible:
				btn.visible = false
		else:
			_unclustered_troubles.append(b)


func apply_view_settings() -> void:
	var flat: bool = main.flat_map_active()
	var thematic: bool = main.is_thematic()
	_overlay.visible = visible and Game.settings.show_labels and not main.interface_hidden and not flat
	_traffic.visible = Game.settings.show_routes and not flat
	trade.set_routes_visible(Game.settings.show_routes)
	crossings.set_routes_visible(Game.settings.show_routes)
	_route_mat.set_shader_parameter("show_routes", Game.settings.show_routes)
	# Keep 3D thematic globe cartographic: suppress close-up 3D landscape props when a thematic map is shown.
	if places:
		places.visible = not thematic
	if town_activity:
		town_activity.visible = not thematic
	if scenery:
		scenery.visible = not thematic
	if not Game.settings.show_routes:
		set_focus({})


func river_at(direction: Vector3) -> Vector3:
	if not main.region_view.close or river_mask.is_empty():
		return Vector3.ZERO
	var hit: Array = main.sim.river_nearest(direction)
	var index: int = hit[4]
	var sources: PackedVector3Array = _river_reaches.get("from", PackedVector3Array())
	var inhabited: PackedByteArray = _river_reaches.get("populated", PackedByteArray())
	# Within a few pixels of the bank: a hair from the screen's own scale at the camera's height.
	var reach_km := clampf(main.rig.dist * _planet_km() * 0.004, 0.04, 1.5)
	if float(hit[0]) > reach_km or index < 0 or index >= inhabited.size() or inhabited[index] == 0:
		return Vector3.ZERO
	return sources[index]


func focus_river(direction: Vector3) -> void:
	_selected_river = direction
	set_focus({})


func river_reading(state: Dictionary) -> Dictionary:
	var i := int(_river_indices.get(_selected_river, -1))
	var inhabited: PackedByteArray = _river_reaches.get("populated", PackedByteArray())
	if i < 0 or i >= inhabited.size() or inhabited[i] == 0:
		return {}
	var so: Dictionary = state.get("society", {})
	var ratio: float = main.sim.get_river_ratio(i)
	var reading := {"last_flow": ratio, "has_reading": int(so.get("season", 0)) > 0}
	var gauge: Dictionary = so.get("river_gauge", {})
	if gauge.get("active", false) and _selected_river.is_equal_approx(gauge.get("direction", Vector3.ZERO)):
		reading = gauge
	return reading


func _sync_marks() -> void:
	var marks: Array = []
	var planet_km := _planet_km()
	# Where a weather tool's moved moisture would go.
	var path: Dictionary = {}
	if main.is_weather(main.weather_tool):
		var pv: Dictionary = main.state.get("preview", {})
		path = main.ui.part2.weather_path(pv) if main.ui else {}
		if not path.is_empty():
			var wetter: bool = not path.rain
			var col := Color(0.45, 0.70, 1.0, 1.7) if wetter else Color(0.95, 0.62, 0.30, 1.7)  # (alpha above 1: with the fill)
			marks.append({"direction": pv["downwind"], "angle": float(pv["radius_km"]) / planet_km, "color": col})
	_wind_path.show_path(path)
	var landing_kind := String(_wind_path.landing_state().get("kind", ""))
	_weather_marks.sync((not path.is_empty() and _wind_path.visible) or landing_kind in ["rain", "clear_skies"])
	_family.show_line(main.ui.part2.fire_sites() if main.ui else [], main.ui.part2.gift_journey() if main.ui else {})
	main.globe.set_marks(marks)


# --- Sprint 7: peoples, routes, marks, voices, the river preview ----------------------------

static func people_colour(id: int) -> Color:
	return PEOPLE_COLOURS[posmod(id, PEOPLE_COLOURS.size())]


func _unshaded(alpha: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	if alpha < 1.0:
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat.albedo_color = Color(1, 1, 1, alpha)
		mat.no_depth_test = false
	return mat


func _disc_multimesh(node_name: String, alpha: float) -> MultiMeshInstance3D:
	var inst := MultiMeshInstance3D.new()
	inst.name = node_name
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var disc := CylinderMesh.new()
	disc.top_radius = 1.0
	disc.bottom_radius = 1.0
	disc.height = 0.05
	disc.radial_segments = 20
	disc.rings = 1
	disc.material = _unshaded(alpha)
	mm.mesh = disc
	inst.multimesh = mm
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


# Compact billboard quad for abandoned-settlement / ruin markers (far_mark.gdshader sizes it in screen space).
func _ruin_mark_multimesh(node_name: String, material: Material) -> MultiMeshInstance3D:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([
		Vector3(-1, 0, -1), Vector3(1, 0, -1), Vector3(1, 0, 1),
		Vector3(-1, 0, -1), Vector3(1, 0, 1), Vector3(-1, 0, 1)])
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	mesh.surface_set_material(0, material)
	var inst := MultiMeshInstance3D.new()
	inst.name = node_name
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.use_custom_data = true
	mm.mesh = mesh
	inst.multimesh = mm
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


func _line_instance(node_name: String) -> MeshInstance3D:
	var inst := MeshInstance3D.new()
	inst.name = node_name
	var mat := _unshaded(1.0)
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	inst.material_override = mat
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


func _planet_km() -> float:
	return float(main.state.get("params", {}).get("radius_km", 6371.0))


# A flat disc lying on the ground at a point, `km` across.
func _disc_at(point: Vector3, km: float, lift: float) -> Transform3D:
	var up := point.normalized()
	var r := km / _planet_km()
	var basis := Basis.looking_at(up.cross(Vector3.RIGHT if absf(up.y) > 0.9 else Vector3.UP).normalized(), up)
	basis = Basis(basis.x * r, up * r, basis.z * r)  # a thin disc: its height scales with it
	return Transform3D(basis, point + up * lift)


# Each people's land (a disc of its colour under each settlement) and its name.
func _sync_peoples(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var peoples: Array = so.get("peoples", [])
	var close: bool = main.region_view.close
	# Only once there is more than one people does each people's colour (and name) mean something.
	if peoples.size() <= 1:
		if not _names.is_empty():
			_clear_names()
		_names_key = ""
		return
	# The labels change only when the peoples do; their places follow a few times a second.
	var key := "%s|" % str(close)
	for p in peoples:
		key += "%d:%s:%d|" % [p["id"], p["name"], 1 if int(p.get("groups", 0)) > 0 else 0]
	var rebuilt := key != _names_key
	if rebuilt:
		_names_key = key
		_clear_names()
		var home := Label.new()
		home.text = "the homeland"
		home.add_theme_font_size_override("font_size", 15)
		home.add_theme_color_override("font_color", Color(0.92, 0.92, 0.88, 0.85))
		home.add_theme_color_override("font_outline_color", Color(0.04, 0.04, 0.06, 0.8))
		home.add_theme_constant_override("outline_size", 6)
		home.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_overlay.add_child(home)
		_names.append({"label": home, "id": -1, "anchor": Vector3.UP, "weight": -1.0})
		for p in peoples:
			if int(p.get("groups", 0)) <= 0:
				continue
			var label := Label.new()
			label.text = String(p["name"]).trim_prefix("the ")
			label.add_theme_font_size_override("font_size", 26 if close else 20)
			label.add_theme_color_override("font_color", people_colour(int(p["id"])).lightened(0.3))
			label.add_theme_color_override("font_outline_color", Color(0.04, 0.04, 0.06, 0.9))
			label.add_theme_constant_override("outline_size", 8)
			label.mouse_filter = Control.MOUSE_FILTER_IGNORE
			_overlay.add_child(label)
			_names.append({"label": label, "id": int(p["id"]), "anchor": Vector3.UP, "weight": float(p["population"])})
	elif Time.get_ticks_msec() - _names_ms < 300:
		return
	_names_ms = Time.get_ticks_msec()
	# Where each name sits: over its people's biggest place, the homeland over the species' origin.
	var by_id := {}
	for p in peoples:
		by_id[int(p["id"])] = p
	var dirs := PackedVector3Array()
	for n in _names:
		var id: int = n["id"]
		dirs.append(state.get("species", {}).get("direction", Vector3.UP) if id < 0 else by_id.get(id, {}).get("heart", Vector3.UP))
		if id >= 0 and by_id.has(id):
			n["weight"] = float(by_id[id]["population"])
	var known: Array = _known()
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	for i in _names.size():
		_names[i]["anchor"] = placed[i] if i < placed.size() else dirs[i]
	_names.sort_custom(func(a, b): return a["weight"] > b["weight"])


func _clear_names() -> void:
	for n in _names:
		(n["label"] as Node).queue_free()
	_names.clear()


# Routes between peoples that have met, and the traffic along trading ones.
func _sync_routes(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var moves: Array = so.get("river_moves", [])
	var now_years: float = state.get("era_years", 0.0)  # sprint 12: society times count from the emergence
	var close: bool = main.region_view.close
	var fading := 0
	for m in moves:
		if now_years - float(m["years"]) <= 50.0:
			fading = int(now_years / 5.0)
	var base_key := "%s|%.3f|%d|%d" % [str(close), _exaggeration(), moves.size(), fading]
	var contacts: Array = so.get("contacts", [])
	var paused_now: bool = state.get("paused", false)
	var now_ms := Time.get_ticks_msec()
	if so.has("routes_visual_key"):
		var fkey := "%d|%s" % [int(so["routes_visual_key"]), base_key]
		if fkey == _route_fast_key and is_same(contacts, _route_contacts_ref):
			return
		if not paused_now and base_key == _route_base_key and _route_ms > 0 and now_ms - _route_ms < 1500:
			return
		_route_fast_key = fkey
		_route_contacts_ref = contacts
	var key := base_key + "|"
	for c in contacts:
		key += "%d-%d:%d:%d:%d:%d:%d|" % [c["a"], c["b"], c["state"], (c["path"] as PackedVector3Array).size(), int(c.get("current", true)),
			traffic_step(c), int(c.get("war", false))]
	if key == _route_key:
		return
	if not paused_now and base_key == _route_base_key and _route_ms > 0 and now_ms - _route_ms < 1500:
		return
	_route_key = key
	_route_base_key = base_key
	_route_ms = now_ms
	_route_lines.clear()
	_route_serial += 1
	var known: Array = _known()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var uvs := PackedVector2Array()
	var uv2s := PackedVector2Array()
	var lift := 25.0 * _exaggeration() / (_planet_km() * 1000.0)
	var batch_dirs := PackedVector3Array()
	var contact_spans: Array = []
	for c in contacts:
		if not c.get("current", true):
			continue
		var path: PackedVector3Array = c["path"]
		if path.size() < 2:
			continue
		var pts := path.duplicate()
		# Neighbouring points on a long straight contact route follow
		# a broad sweep instead of sharing a row of district centres.
		for j in range(1, pts.size() - 1):
			var side := pts[j].cross(pts[j+1] - pts[j-1]).normalized()
			pts[j] = (pts[j] + side * (sin(j * 0.71 + path[0].y * 90.0) * 4.0 / _planet_km())).normalized()
		for pass_i in 3:
			pts = _chaikin(pts)
		contact_spans.append([c, batch_dirs.size(), pts.size()])
		batch_dirs.append_array(pts)
	var bed_spans: Array = []
	for m in moves:
		var age := now_years - float(m["years"])
		var bed: PackedVector3Array = m.get("dried", PackedVector3Array())
		if age > 50.0 or bed.size() < 2:
			continue
		var left: Dictionary = main.sim.dry_bed(bed, float(m["flow_km3"]))
		bed_spans.append([age, batch_dirs.size(), (left["points"] as PackedVector3Array).size(), float(left["width_km"])])
		batch_dirs.append_array(left["points"])
	var all_placed := PackedVector3Array()
	if not batch_dirs.is_empty():
		all_placed = main.sim.surface_points(known[0], known[1], batch_dirs, _exaggeration(), close)
	for entry in contact_spans:
		var c: Dictionary = entry[0]
		var b0: int = entry[1]
		var cnt: int = entry[2]
		var placed := all_placed.slice(b0, b0 + cnt)
		for k in placed.size():
			placed[k] = placed[k] + placed[k].normalized() * lift
		var state_i: int = c["state"]
		_route_lines.append({"points": placed, "state": state_i, "contact": c})
		var col := Color(0.92, 0.86, 0.70, ROUTE_REST_ALPHA)
		if state_i == 1:
			col = Color(1.0, 0.78, 0.34, ROUTE_TRADE_ALPHA)
		elif state_i == 2:
			col = Color(0.95, 0.28, 0.20, ROUTE_RAID_ALPHA)
		var step_t := traffic_step(c)
		var busy_01 := clampf(float(step_t) / float(TRAFFIC_DOTS_ROUTE), 0.0, 1.0)
		var width_km := (0.32 if close else 1.6) * (1.0 if state_i == 0 else 1.45) * (1.0 + 0.30 * step_t if state_i == 1 else 1.0)
		_uv_ribbon(placed, width_km, col, Vector2(float(state_i), route_flow(c, busy_01)), verts, cols, uvs, uv2s)
	# A moved river's dry old bed, for half a century, fading.
	for entry in bed_spans:
		var age: float = entry[0]
		var b0: int = entry[1]
		var cnt: int = entry[2]
		var placed_bed := all_placed.slice(b0, b0 + cnt)
		for k in placed_bed.size():
			placed_bed[k] = placed_bed[k] + placed_bed[k].normalized() * lift * 1.4
		# A little wider than its water was: gravel and bare banks.
		_uv_ribbon(placed_bed, clampf(2.4 * float(entry[3]), 0.3, 1.0) if close else 2.6, Color(0.42, 0.35, 0.25, 0.9 * (1.0 - age / 60.0)),
			Vector2(3.0, 0.0), verts, cols, uvs, uv2s)
	if verts.is_empty():
		_routes.mesh = null
		_traffic.multimesh.instance_count = 0
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_TEX_UV2] = uv2s
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_routes.mesh = mesh


# A continuous mitered ribbon along `pts` with arc-length UV.x, cross-width UV.y (0..1),
# and per-vertex metadata in UV2 (used by cartographic_border.gdshader and trade_route.gdshader).
func _uv_ribbon(pts: PackedVector3Array, width_km: float, col: Color, meta: Vector2,
		verts: PackedVector3Array, cols: PackedColorArray, uvs: PackedVector2Array, uv2s: PackedVector2Array) -> void:
	var n := pts.size()
	if n < 2:
		return
	var half := width_km * 0.5 / _planet_km()
	var left_pts := PackedVector3Array()
	var right_pts := PackedVector3Array()
	var arc := PackedFloat32Array()
	left_pts.resize(n)
	right_pts.resize(n)
	arc.resize(n)
	var dist := 0.0
	for k in n:
		var p := pts[k]
		if k > 0:
			dist += pts[k - 1].distance_to(p) * 100.0
		arc[k] = dist
		var up := p.normalized()
		var tan_v := Vector3.ZERO
		if k > 0:
			tan_v += (p - pts[k - 1]).normalized()
		if k < n - 1:
			tan_v += (pts[k + 1] - p).normalized()
		if tan_v.length_squared() < 1e-10:
			tan_v = up.cross(Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT)
		var side := up.cross(tan_v).normalized() * half
		left_pts[k] = p - side
		right_pts[k] = p + side
	for k in n - 1:
		var a0 := left_pts[k]
		var a1 := right_pts[k]
		var b0 := left_pts[k + 1]
		var b1 := right_pts[k + 1]
		var ua := arc[k]
		var ub := arc[k + 1]
		verts.append_array([a0, a1, b0, a1, b1, b0])
		uvs.append_array([Vector2(ua, 0.0), Vector2(ua, 1.0), Vector2(ub, 0.0),
			Vector2(ua, 1.0), Vector2(ub, 1.0), Vector2(ub, 0.0)])
		for _v in 6:
			cols.append(col)
			uv2s.append(meta)


# A ribbon along points, as triangles; dashed leaves every other stretch out.
func _ribbon(pts: PackedVector3Array, width_km: float, col: Color, verts: PackedVector3Array, cols: PackedColorArray, dashed: bool) -> void:
	var half := width_km * 0.5 / _planet_km()
	for k in pts.size() - 1:
		if dashed and k % 2 == 1:
			continue
		var a := pts[k]
		var b := pts[k + 1]
		var side := a.normalized().cross(b - a).normalized() * half
		for v in [a - side, a + side, b - side, a + side, b + side, b - side]:
			verts.append(v)
			cols.append(col)


# Sprint 9: traffic. Dots move along a trading route from the side that
# gives to the side that takes; how many follows the food the route carried
# in its last full year (and salt, a steady trickle). They are traffic, not
# people or loads: none on a route that carries nothing, more on a busy one.
# They move only while time runs, a little faster at the faster speeds; with
# reduced motion they stand evenly along the route. Close up and regional
# only; from orbit the route's breadth says it.
# The trade pulse's way along a contact's route, for trade_route.gdshader's
# UV2.y: busy (0 to 1) signed by the way most goods went (+: people a to b,
# along the path; -: b to a, against it), or busy + 2 when they went both
# ways alike (the pulse then stays put). No traffic, no pulse: 0.
static func route_flow(c: Dictionary, busy: float) -> float:
	if busy <= 0.0:
		return 0.0
	var fab := float(c.get("food_ab", 0.0)) + (1.0 if c.get("salt_ab", false) else 0.0)
	var fba := float(c.get("food_ba", 0.0)) + (1.0 if c.get("salt_ba", false) else 0.0)
	var share := fab / (fab + fba) if fab + fba > 0.0 else 0.5
	if share >= 0.6:
		return busy
	if share <= 0.4:
		return -busy
	return busy + 2.0


static func traffic_step(c: Dictionary) -> int:
	if int(c.get("state", 0)) != 1 or not c.get("current", true) or c.get("war", false):
		return 0
	var food: float = float(c.get("traffic", 0.0))
	var salt := 1 if c.get("salt_ab", false) or c.get("salt_ba", false) else 0
	return mini(TRAFFIC_DOTS_ROUTE, salt + clampi(int(round(2.0 * log(1.0 + food) / log(10.0))), 0, TRAFFIC_DOTS_ROUTE - 1))


func _move_traffic() -> void:
	var now := Time.get_ticks_msec()
	var dt := minf(float(now - _traffic_ms) / 1000.0, 0.1) if _traffic_ms > 0 else 0.0
	_traffic_ms = now
	var mm := _traffic.multimesh
	if zoom_band() != 0:
		mm.instance_count = 0   # sprint 14: the dots are close-up detail; the regional view shows the lines alone
		_traffic_key = []
		return
	var running: bool = not main.state.get("paused", true)
	if running and not UiMotion.reduced():
		# Sprint 11: a steady pace on screen whatever the speed (traffic, not travellers), a little quicker fast.
		_traffic_phase += dt * 0.05 * (1.0 + 0.25 * clampf(log(main.speed_years_per_second() / 0.25) / log(3.3), 0.0, 4.0))
	if running and not _traffic_key.is_empty() and _traffic_key[0] == _route_serial and _traffic_key[1] == 0 and now - _traffic_upload_ms < 50:
		return
	# Sprint 12 (review F6.6): the dots stand still while paused; write them
	# only when the routes, the zoom or the phase changed.
	var key := [_route_serial, zoom_band(), _traffic_phase, UiMotion.reduced()]
	if key == _traffic_key:
		return
	_traffic_key = key
	_traffic_upload_ms = now
	var plan: Array = []  # [points, count, a_to_b share]
	var total := 0
	for r in _route_lines:
		var c: Dictionary = r.get("contact", {})
		var n := traffic_step(c)
		if n <= 0 or (r["points"] as PackedVector3Array).size() < 2:
			continue
		var fab := float(c.get("food_ab", 0.0)) + (1.0 if c.get("salt_ab", false) else 0.0)
		var fba := float(c.get("food_ba", 0.0)) + (1.0 if c.get("salt_ba", false) else 0.0)
		plan.append([r["points"], n, fab / maxf(fab + fba, 1e-9) if fab + fba > 0.0 else 0.5])
		total += n
	var scale := minf(1.0, float(TRAFFIC_DOTS_MAX) / maxf(float(total), 1.0))
	var count := 0
	for pl in plan:
		pl[1] = maxi(1, int(round(pl[1] * scale)))
		count += pl[1]
	mm.instance_count = count
	if count == 0:
		return
	var close: bool = zoom_band() == 0
	var r_km := 0.32
	var s := r_km / _planet_km()
	var i := 0
	for pl in plan:
		var pts: PackedVector3Array = pl[0]
		var n: int = pl[1]
		var forward := int(round(n * float(pl[2])))
		for j in n:
			var f := fposmod((0.0 if UiMotion.reduced() else _traffic_phase) + (float(j) + 0.5) / n, 1.0)
			var u := f if j < forward else 1.0 - f   # giver to taker
			var x := u * (pts.size() - 1)
			var k := mini(int(x), pts.size() - 2)
			var p := pts[k].lerp(pts[k + 1], x - k)
			mm.set_instance_transform(i, Transform3D(Basis().scaled(Vector3(s, s, s)), p + p.normalized() * s))
			mm.set_instance_color(i, Color(1.0, 0.93, 0.70))
			i += 1


# 0 close up, 1 regional (the close-up camera pulled back), 2 the planet view.
func zoom_band() -> int:
	if not main.region_view.close:
		return 2
	return 0 if main.rig.dist <= 0.05 else 1


# Sprint 9: the land each people uses (the core's land use: villages and the
# land they work, never empty land). One people's land is tinted its colour;
# land two peoples share is striped in both; the outline runs inside each
# people's edge in its colour over a dark line, so two peoples whose colours
# are alike still part where their lands meet. No land is drawn from orbit
# close to the halo's size: there the tint alone.
var _territory_task := -1
var _territory_result := {}
var _territory_placement := ""


func _placement_key(state: Dictionary) -> String:
	var settled_rev: int = main.region_view.terrain_revision if (main.region_view.close and main.region_view.is_settled()) else 0
	return "%d|%d|%.4f|%s|%d" % [_placement_serial, int(state.get("grid_generation", 0)),
		_exaggeration(), str(main.region_view.close), settled_rev]


func _exit_tree() -> void:
	_join_site_prefetch()
	_finish_territory(true)
	_finish_farms(true)
	_finish_river_build(true)
	_finish_courses(true)
	_finish_river_gpu(true)


func _finish_territory(discard: bool) -> void:
	if _territory_task < 0 or (not discard and not WorkerThreadPool.is_task_completed(_territory_task)):
		return
	WorkerThreadPool.wait_for_task_completion(_territory_task)
	_territory_task = -1
	if not discard:
		if _territory_placement == _placement_key(main.state):
			_apply_territory(_territory_result)
		else:
			_territory_key = ""
	_territory_result = {}


func _apply_territory(result: Dictionary) -> void:
	for node in [_territory, _outline]:
		var wash: bool = node == _territory
		var arrays: Array = result.wash if wash else result.outline
		if arrays.is_empty():
			node.mesh = null
			continue
		var mesh := ArrayMesh.new()
		var flags := (Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT) if wash else 0
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, flags)
		node.mesh = mesh


func _sync_territory(state: Dictionary) -> void:
	var so: Dictionary = state.society
	var close: bool = main.region_view.close
	var placement := _placement_key(state)
	var key := "%s|%d|%d" % [placement, so.get("land_use_key", 0), int(so.peoples.size() > 1)]
	if key == _territory_key:
		return
	# Coalesce changes during a build without blocking the main thread while running.
	if _territory_task >= 0:
		if not state.paused:
			return
		_finish_territory(true)
	_territory_key = key
	_territory_placement = placement
	if so.peoples.size() < 2:
		_territory.mesh = null
		_outline.mesh = null
		return
	var known := _known()
	var ex := _exaggeration()
	var lift := (35.0 if close else 65.0) * ex / (_planet_km() * 1000.0)
	var build: Callable = main.sim.build_territory_meshes.bind(known[0], known[1], ex, close, lift,
		placement, PackedColorArray(PEOPLE_COLOURS), 1.5 if close else 7.0)
	if state.paused or _territory.mesh == null:
		_apply_territory(build.call())
	else:
		_territory_task = WorkerThreadPool.add_task(func(): _territory_result = build.call(), false, "territory")


static func _vec_key(v: Vector3) -> Vector3i:
	return Vector3i(int(round(v.x * 10000.0)), int(round(v.y * 10000.0)), int(round(v.z * 10000.0)))


# Chains unordered border edge segments belonging to the same people into
# continuous polylines/loops so corners can be gently rounded.
func _chain_border_polylines(ea: PackedVector3Array, eb: PackedVector3Array, ein: PackedVector3Array,
		ep: PackedInt32Array, inset: float) -> Array:
	var by_people := {}
	for i in ea.size():
		var pid: int = ep[i]
		if not by_people.has(pid):
			by_people[pid] = []
		var a := ea[i].slerp(ein[i], inset)
		var b := eb[i].slerp(ein[i], inset)
		(by_people[pid] as Array).append([_vec_key(ea[i]), _vec_key(eb[i]), a, b])
	var result: Array = []
	for pid in by_people:
		var segs: Array = by_people[pid]
		var adj := {}
		for idx in segs.size():
			var s: Array = segs[idx]
			for end_k in [s[0], s[1]]:
				if not adj.has(end_k):
					adj[end_k] = []
				(adj[end_k] as Array).append(idx)
		var used := {}
		for idx in segs.size():
			if used.has(idx):
				continue
			used[idx] = true
			var s0: Array = segs[idx]
			var pts: Array = [s0[2], s0[3]]
			var start_k: Vector3i = s0[0]
			var end_k: Vector3i = s0[1]
			# Extend forward from end_k
			while true:
				var next_idx := -1
				for cand in adj.get(end_k, []):
					if not used.has(cand):
						next_idx = cand
						break
				if next_idx < 0:
					break
				used[next_idx] = true
				var sn: Array = segs[next_idx]
				if sn[0] == end_k:
					pts.append(sn[3])
					end_k = sn[1]
				else:
					pts.append(sn[2])
					end_k = sn[0]
			# Extend backward from start_k
			while true:
				var prev_idx := -1
				for cand in adj.get(start_k, []):
					if not used.has(cand):
						prev_idx = cand
						break
				if prev_idx < 0:
					break
				used[prev_idx] = true
				var sp: Array = segs[prev_idx]
				if sp[1] == start_k:
					pts.push_front(sp[2])
					start_k = sp[0]
				else:
					pts.push_front(sp[3])
					start_k = sp[1]
			var closed: bool = start_k == end_k and pts.size() >= 4
			result.append({"people": pid, "points": PackedVector3Array(pts), "closed": closed})
	return result


# Applies a single light Chaikin pass (0.22 / 0.78) to soften harsh 120-degree hex
# corners into organic cartographic ink curves while hugging the hex territory closely.
static func _soften_border(pts: PackedVector3Array, closed: bool) -> PackedVector3Array:
	var n := pts.size()
	if n < 3:
		return pts
	var out := PackedVector3Array()
	if closed:
		var m := n - 1  # last point duplicates first
		for k in m:
			var a := pts[k]
			var b := pts[(k + 1) % m]
			out.append(a.lerp(b, 0.22).normalized())
			out.append(a.lerp(b, 0.78).normalized())
		if out.size() > 0:
			out.append(out[0])
	else:
		out.append(pts[0])
		for k in n - 1:
			var a := pts[k]
			var b := pts[k + 1]
			out.append(a.lerp(b, 0.22).normalized())
			out.append(a.lerp(b, 0.78).normalized())
		out.append(pts[n - 1])
	return out


func _uv_mesh_of(verts: PackedVector3Array, cols: PackedColorArray, uvs: PackedVector2Array) -> ArrayMesh:
	if verts.is_empty():
		return null
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# How far a ruin has worn, 0 fresh to 1 gone, by the simulation's own stage (the houses' or, if the
# works outlast them, the works').
static func ruin_wear(m: Dictionary) -> float:
	var houses := (float(m.get("stage", 0)) + float(m.get("stage_t", 0.0))) / 5.0
	if int(m.get("works", 0)) == 0:
		return houses
	return minf(houses, (float(m.get("works_stage", 0)) + float(m.get("works_stage_t", 0.0))) / 5.0)


# Whether anything of it is still drawn: its houses (a fading trace until 85% through the last stage) or its works.
static func ruin_drawn(m: Dictionary) -> bool:
	if int(m.get("stage", 0)) < 4 or float(m.get("stage_t", 0.0)) <= 0.85:
		return true
	return int(m.get("works", 0)) != 0 and (int(m.get("works_stage", 0)) < 4 or float(m.get("works_stage_t", 0.0)) <= 0.8)


# Ruins as quiet broken rings from the regional zoom out, fading with age. They are redrawn when a
# ruin's stage steps (a tenth of the way through the five), not every frame.
func _sync_land_marks(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var close: bool = main.region_view.close
	var places_on := close and places.active()
	if _marks_mat != null:
		_marks_mat.set_shader_parameter("places_on", 1.0 if places_on else 0.0)
	var marks_src: Array = so.get("marks", [])
	if so.has("marks_key"):
		var era_bucket := int(floor(float(state.get("era_years", 0.0)) * 2.0))
		var fkey := "%d|%d|%s|%s|%.3f" % [int(so["marks_key"]), era_bucket, str(close), str(places_on), _exaggeration()]
		if fkey == _marks_fast_key and is_same(marks_src, _marks_arr_ref):
			return
		_marks_fast_key = fkey
		_marks_arr_ref = marks_src
	var marks: Array = []
	var steps := PackedInt32Array()
	for m in marks_src:
		if ruin_drawn(m):
			marks.append(m)
			steps.append(int(m.cell))
			steps.append(int(ruin_wear(m) * 10.0))
	if marks.is_empty():
		if _marks_mm.multimesh.instance_count != 0:
			_marks_mm.multimesh.instance_count = 0
		_marks_key = ""
		_mark_list = []
		_mark_points = PackedVector3Array()
		return
	var key := "%d|%s|%s|%.3f|%d" % [marks.size(), str(close), str(places_on), _exaggeration(), hash(steps)]
	if key == _marks_key:
		return
	_marks_key = key
	var mm := _marks_mm.multimesh
	mm.instance_count = marks.size()
	var known: Array = _known()
	var dirs := PackedVector3Array()
	for m in marks:
		dirs.append(m["direction"])
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	_mark_list = marks
	_mark_points = points
	var lift := 35.0 * _exaggeration() / (_planet_km() * 1000.0)
	for i in marks.size():
		var m: Dictionary = marks[i]
		var wear := ruin_wear(m)
		var c := RUIN_RING
		if int(m.get("cause", 0)) == 2:
			c = RUIN_RING_FLOOD
		elif bool(m.get("burned", false)):
			c = RUIN_RING_BURNED
		c.a = 0.66 * pow(1.0 - wear, 0.85) + (0.24 if wear < 0.95 else 0.08)
		var at: Vector3 = points[i] if i < points.size() else dirs[i]
		var size_mul := clampf(0.84 + 0.03 * float(m.get("homes", 3)), 0.86, 1.14)
		mm.set_instance_transform(i, Transform3D(Basis.IDENTITY, at + at.normalized() * lift))
		mm.set_instance_color(i, c)
		mm.set_instance_custom_data(i, Color(wear, size_mul, float(int(m.get("cause", 0))), 0.0))


# The places the pointer can find a ruin at, close up where they are drawn (PlacesView sets a ruin
# beside a living place); kept for the tip and the click.
func _sync_old_sites(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var close: bool = main.region_view.close
	var rser: int = places.ruin_serial if places != null else 0
	var marks_src: Array = so.get("marks", [])
	if so.has("marks_key"):
		var era_bucket := int(floor(float(state.get("era_years", 0.0)) * 2.0))
		var fkey := "%d|%d|%s|%.3f|%d" % [int(so["marks_key"]), era_bucket, str(close), _exaggeration(), rser]
		if fkey == _sites_fast_key and is_same(marks_src, _sites_marks_ref):
			return
		_sites_fast_key = fkey
		_sites_marks_ref = marks_src
	var sites: Array = []
	for m in marks_src:
		if ruin_drawn(m):
			sites.append(m)
	var key := "%s|%.3f|%d" % [str(close), _exaggeration(), rser]
	var same := sites.size() == _site_list.size()
	if same and key == _sites_key:
		for i in sites.size():
			if sites[i].cell != _site_list[i].cell or sites[i].years != _site_list[i].years:
				same = false
				break
	_site_list = sites
	if key == _sites_key and same:
		return
	_sites_key = key
	_site_points.clear()
	if sites.is_empty() or not close:
		return
	var dirs := PackedVector3Array()
	for m in sites:
		dirs.append(places.ruin_sites.get(PlacesView.ruin_key(m), m["direction"]))
	var known: Array = _known()
	_site_points = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)


# A flood's old village site on a cell (the Sprint 8 inspector's).
static func old_site_at(state: Dictionary, cell: int) -> Dictionary:
	for m in state.get("society", {}).get("marks", []):
		if int(m["kind"]) == 2 and int(m.get("cell", -1)) == cell:
			return m
	return {}


# Any ruin still drawn on a cell (a flood's site first): the inspector's.
static func ruin_on(state: Dictionary, cell: int) -> Dictionary:
	var found := {}
	for m in state.get("society", {}).get("marks", []):
		if int(m.get("cell", -1)) == cell and ruin_drawn(m) and (found.is_empty() or int(m["kind"]) == 2):
			found = m
	return found


# What a ruin is called, by how it ended: "Burned village" where the people stayed and rebuilt, "Village
# left after a raid" or "Village left in war" where they went, "Old village site" for the flood's.
# Towns and Cities: what the rename key would rename at a screen point: a place, a volcano or a
# fault that broke, else the region of the land under it. {kind, id, where, name, what} (a NameKind,
# as SimCore.rename takes it); empty when the pointer is on nothing it can name.
func rename_target(screen: Vector2) -> Dictionary:
	var cam := get_viewport().get_camera_3d()
	if cam == null or not visible:
		return {}
	var close: bool = main.region_view.close
	var hit := _settlement_at(cam, screen, close)
	if not hit.is_empty():
		var g: Dictionary = main.sim.get_group(hit.id)
		if not g.is_empty() and String(g.get("name", "")) != "":
			return {"kind": 0, "id": int(g["id"]), "where": Vector3.UP, "name": String(g["name"]),
				"what": "%s, in %s" % [String(g["name"]), String(g.get("place", ""))]}
	var sight := _ground_sight_at(screen)
	if not sight.is_empty():
		return {"kind": 2 if sight.get("eruption", false) else 3, "id": int(sight["feature"]), "where": sight["direction"],
			"name": String(sight["name"]), "what": Game.sentence(String(sight["name"]))}
	var dir: Vector3 = main.pick(screen)
	if dir == Vector3.ZERO:
		return {}
	var r: Dictionary = main.sim.region_at(dir)
	if r.is_empty():
		return {}
	return {"kind": 1, "id": int(r["id"]), "where": dir, "name": String(r["name"]),
		"what": "%s: the land round the pointer, about 220 km across, as its places and its volcanoes are named" % String(r["name"])}


func _ground_sight_at(screen: Vector2) -> Dictionary:
	if _sight_list.is_empty():
		return {}
	if main.flat_map_active():
		var best_i := -1
		var best_d := 16.0
		for i in _sight_list.size():
			var dir: Vector3 = _sight_list[i].get("direction", Vector3.ZERO)
			var sp: Vector2 = main.flat_map.project(dir)
			if sp.x < -1e8:
				continue
			var d := sp.distance_to(screen)
			if d < best_d:
				best_d = d
				best_i = i
		return _sight_list[best_i] if best_i >= 0 else {}
	var cam := get_viewport().get_camera_3d()
	if cam == null or _sight_points.size() != _sight_list.size():
		return {}
	var index := SimCore.nearest_point_on_screen(_sight_points, screen, main.rig.view_transform(),
		cam.get_camera_projection(), get_viewport().get_visible_rect().size, cam.near, 16.0)
	return _sight_list[index] if index >= 0 and index < _sight_list.size() else {}


static func ruin_title(m: Dictionary) -> String:
	match int(m.get("cause", 0)):
		3:
			return "Quarter left as the town shrank"
		2:
			return "Old village site"
		1:
			return "Village left in war"
	return "Burned village" if int(m.get("kind", 0)) == 0 else "Village left after a raid"


# The lines under the title: when, who, what is left, who came after.
static func ruin_lines(m: Dictionary) -> Array:
	var verb := "Burned" if int(m.get("kind", 0)) == 0 else "Left"
	var ago := float(Game.part2_years(float(m.get("age_years", 0.0))))
	var about := "less than a year" if ago < 1.0 else ("about %d year%s" % [roundi(ago), "" if roundi(ago) == 1 else "s"] if ago < 10.0 else "about %d years" % (roundi(ago / 5.0) * 5))
	var lines: Array = ["%s in year %d · %s ago" % [verb, Game.part2_year(float(m["years"])), about]]
	var who := String(m.get("people_name", ""))
	if who != "":
		lines.append("Home of " + who)
	var left := String(m.get("left", ""))
	if left != "":
		lines.append("What is left: " + left)
	if float(m.get("later_years", -1.0)) >= 0.0 and String(m.get("later_people_name", "")) != "":
		lines.append("Later, %s settled beside it in year %d" % [m["later_people_name"], Game.part2_year(float(m["later_years"]))])
	return lines


# A place's roles (the towns::Role bits: market, port, chief's seat, crossing, shrine) as words.
static func roles_words(bits: int) -> String:
	var out: Array = []
	for i in ROLE_NAMES.size():
		if bits & (1 << i):
			out.append(ROLE_NAMES[i])
	return ", ".join(out)


# Quiet markers are independent of settlement labels and open a role's history.
func _sync_recurring_voices(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var focus: Vector3 = main.rig.target
	var key := "%s:%s:%.2f:%.2f:%.2f" % [so.get("recurring_key", 0), main.region_view.close, focus.x, focus.y, focus.z]
	if key == _recurring_key:
		return
	_recurring_key = key
	if not main.region_view.close:
		for mark in _recurring_marks:
			(mark["button"] as Node).queue_free()
		_recurring_marks.clear()
		_recurring_layout = "invalid"
		return
	var known: Array = _known()
	# The binding filters and ranks roles without allocating an entry for every
	# place in a large world. All roles remain in the chronicle's place list.
	var voices: Array = main.sim.get_recurring_markers(known[0], float(known[1]) / _planet_km(), focus, RECURRING_MARKS_SHOWN)
	var directions := PackedVector3Array()
	var parts: Array = []
	for voice in voices:
		directions.append(voice["direction"])
		parts.append("%s:%s:%s" % [voice["cell"], voice["role"], voice["label"]])
	var layout := "|".join(parts)
	if layout == _recurring_layout:
		return
	_recurring_layout = layout
	var old := {}
	for mark in _recurring_marks:
		old[mark["key"]] = mark
	var next: Array = []
	var placed := PackedVector3Array()
	if not voices.is_empty():
		placed = main.sim.surface_points(known[0], known[1], directions, _exaggeration(), true)
	for i in voices.size():
		var voice: Dictionary = voices[i]
		var cell := int(voice["cell"])
		var role := int(voice["role"])
		var mark_key := "%d:%d" % [cell, role]
		var button: Button
		if old.has(mark_key):
			button = old[mark_key]["button"]
			old.erase(mark_key)
		else:
			button = Button.new()
			button.flat = true
			button.focus_mode = Control.FOCUS_NONE
			button.custom_minimum_size = Vector2(20, 20)
			button.tooltip_text = String(voice["label"]) + " - follow this voice"
			button.pressed.connect(func(): main.chronicles_panel.watch_voice(cell, role))
			var icon := UiIcons.view("voices", 20, Color(0.92, 0.87, 0.76, 0.92))
			icon.fill = Color(0.08, 0.07, 0.06, 0.68)
			icon.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
			button.add_child(icon)
			_overlay.add_child(button)
		next.append({"key": mark_key, "button": button, "anchor": placed[i] if i < placed.size() else directions[i]})
	for mark in old.values():
		(mark["button"] as Node).queue_free()
	_recurring_marks = next


# The latest voices, close up, by the place that spoke: a few at a time,
# each for some seconds.
func _sync_voices(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	# Voices on the land close up, and only at speeds where one can be read before the next
	# (up to 3 years a second); the chronicles panel keeps them all.
	var readable: bool = main.speed_years_per_second() <= 3.0 or bool(state.get("paused", false))
	if not main.region_view.close or not readable:
		for v in _voice_labels:
			(v["label"] as Node).queue_free()
		_voice_labels.clear()
		return
	if int(so.get("voice_count", 0)) == 0:
		return
	var vk: int = int(so.get("voice_key", 0))
	if vk == _voice_key_seen or (Time.get_ticks_msec() - _voices_ms < 1000 and not state.get("paused", false)):
		return
	_voice_key_seen = vk
	_voices_ms = Time.get_ticks_msec()
	var voices: Array = main.sim.get_voices()
	if voices.is_empty():
		return
	var newest: int = voices[-1]["id"]
	if _voice_seen < 0:
		_voice_seen = newest - 2  # on entering, the last couple
	if newest <= _voice_seen:
		return
	var known: Array = _known()
	for v in voices:
		if int(v["id"]) <= _voice_seen:
			continue
		var dir: Vector3 = v["direction"]
		if not main.sim.knows_place(dir):
			continue
		_show_voice(v, known)
	_voice_seen = newest


# Sprint 9: a voice is a small speech mark of its people's colour over the
# place that spoke; the words show when the pointer rests on it, and the
# chronicles keep them all.
func _show_voice(v: Dictionary, known: Array) -> void:
	while _voice_labels.size() >= VOICES_SHOWN:
		(_voice_labels[0]["label"] as Node).queue_free()
		_voice_labels.remove_at(0)
	var mark := UiIcons.view("voices", 26, Color(0.06, 0.06, 0.08))
	mark.fill = people_colour(int(v["people"]))
	_overlay.add_child(mark)
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([v["direction"]]), _exaggeration(), true)
	var at: Vector3 = placed[0] if placed.size() > 0 else (v["direction"] as Vector3)
	var by := String(v["speaker"])
	if v["role"] not in ["the landing", "the granary"]:
		by += ", %s of %s" % [v["role"], v["people_name"]]
	_voice_labels.append({"label": mark, "anchor": at, "until": Time.get_ticks_msec() + int(VOICE_SECONDS * 1000.0),
		"text": String(v["text"]), "by": by, "people": int(v["people"])})


func _fade_voices() -> void:
	var now := Time.get_ticks_msec()
	for i in range(_voice_labels.size() - 1, -1, -1):
		var v: Dictionary = _voice_labels[i]
		var left := int(v["until"]) - now
		var panel: Control = v["label"]
		if left <= 0:
			panel.queue_free()
			_voice_labels.remove_at(i)
		elif left < 1500:
			panel.modulate.a = left / 1500.0


# Lays the names and voices out on the screen over their places: hidden on
# the far side of the globe, and never on top of one another (the bigger
# people's name, and the newer voice, win).
func _sync_landmark_labels(state: Dictionary) -> void:
	var active := {}
	var marks: Array = state.get("society", {}).get("landmarks", [])
	var places_at := PackedVector3Array()
	for mark in marks:
		places_at.append(mark.direction)
	var points := PackedVector3Array()
	if not places_at.is_empty():
		var known := _known()
		points = main.sim.surface_points(known[0], known[1], places_at, _exaggeration(), main.region_view.close)
	for i in marks.size():
		var mark: Dictionary = marks[i]
		var id: int = mark.record
		active[id] = true
		if not _landmark_labels.has(id):
			var button := UiTheme.button("", func(): main.show_record_chain(id), true)
			_overlay.add_child(button)
			if _landmark_block == null:
				_landmark_block = BoxMesh.new()
				var stone := StandardMaterial3D.new()
				stone.albedo_color = Color("b5a480")
				stone.roughness = 0.94
				_landmark_block.material = stone
			_landmark_labels[id] = {"button": button}
		var label: Dictionary = _landmark_labels[id]
		var marker: Button = label.button
		marker.text = "Ruins · " + String(mark.name) if mark.ruin else "◆ " + String(mark.name)
		var at: Vector3 = points[i] if i < points.size() else mark.direction
		label.direction = at
		var key := Vector2i(int(mark.kind), int(mark.ruin))
		if label.get("shape") != key:
			if label.has("mesh"):
				label.mesh.queue_free()
			label.mesh = _landmark_body(key.x, mark.ruin)
			label.shape = key
			add_child(label.mesh)
		var marker_mesh: Node3D = label.mesh
		marker_mesh.transform = _disc_at(at, 0.044, 0.0)
		marker_mesh.visible = main.region_view.close
	for id in _landmark_labels.keys():
		if not active.has(id):
			_landmark_labels[id].button.queue_free()
			_landmark_labels[id].mesh.queue_free()
			_landmark_labels.erase(id)


func _landmark_body(kind: int, ruin: bool) -> Node3D:
	var body := Node3D.new()
	var parts: Array[Vector3] = []
	if ruin:
		parts = [Vector3(-0.25, 0.14, 0.12), Vector3(0.2, 0.08, -0.15)]
	else:
		match kind:
			0: # flood stair
				for i in 4:
					parts.append(Vector3(0, 0.13 + 0.13 * i, (i - 1.5) * 0.20))
			1: # stone circle
				for i in 8:
					var angle := TAU * i / 8.0
					parts.append(Vector3(cos(angle) * 0.43, 0.33, sin(angle) * 0.43))
			2: # beacon tower
				parts = [Vector3(0, 0.98, 0)]
			3: # the paired crossing markers
				parts = [Vector3(-0.45, 0.62, 0), Vector3(0.45, 0.62, 0)]
			4: # public grain house
				parts = [Vector3(-0.25, 0.57, 0), Vector3(0.25, 0.57, 0)]
			14: # memorial stones
				parts = [Vector3(-0.26, 0.40, 0), Vector3(0, 0.65, 0), Vector3(0.26, 0.40, 0)]
			16: # protected trees
				var crown := SphereMesh.new()
				crown.radius = 0.19
				crown.height = 0.43
				crown.radial_segments = 8
				crown.rings = 4
				var leaves := StandardMaterial3D.new()
				leaves.albedo_color = Color("435c38")
				leaves.roughness = 1.0
				crown.material = leaves
				for at in [Vector3(-0.28, 0.47, 0.10), Vector3(0.25, 0.50, 0.13), Vector3(0.02, 0.53, -0.23)]:
					var tree := MeshInstance3D.new()
					tree.mesh = crown
					tree.position = at
					body.add_child(tree)
					parts.append(Vector3(at.x, 0.42, at.z))
			_: # shared landing
				parts = [Vector3(0, 0.18, -0.35), Vector3(0, 0.18, 0.18)]
	for part in parts:
		var block := MeshInstance3D.new()
		block.mesh = _landmark_block
		block.position = Vector3(part.x, part.y * 0.5, part.z)
		var broad := ruin or kind == 0 or kind == 4 or kind == 9
		var thickness := 0.065 if kind == 16 else 0.19
		block.scale = Vector3(0.43 if broad else thickness, part.y, 0.33 if broad else thickness)
		body.add_child(block)
	return body


func _place_labels() -> void:
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return
	var cam_dir: Vector3 = main.rig.eye().normalized()
	var taken: Array[Rect2] = []
	var screen := get_viewport().get_visible_rect()
	_family.reserve_fire(cam, taken)
	for place in _landmark_labels.values():
		var landmark: Button = place.button
		var pdir: Vector3 = place.direction
		if main.rig.distance >= 0.10 or pdir.dot(cam_dir) <= 0.0:
			landmark.visible = false
			continue
		var point := _screen_point(cam, pdir)
		landmark.visible = screen.has_point(point)
		if landmark.visible:
			var size: Vector2 = place.get("size", Vector2.ZERO)
			if size == Vector2.ZERO:
				size = landmark.get_combined_minimum_size()
				place["size"] = size
			var rect := Rect2(point - Vector2(size.x * 0.5, size.y + 36.0), size)
			landmark.position = rect.position
			if landmark.size != size:
				landmark.size = size
			taken.append(rect)
	# Trouble is readable with or without settlement names.
	# Hierarchy: planet dominates from orbit (top HUD alert pill summarizes crises); regional/local
	# zoom reveals compact shape-coded trouble indicators; Historical Atlas clears live HUD clutter.
	_update_trouble_clusters()
	var rig_dist: float = main.rig.dist if main.rig != null else 0.5
	var atlas_open: bool = atlas_overlay != null and atlas_overlay.is_active()
	var horizon_dot := maxf(0.0, 1.0 / (1.0 + maxf(rig_dist, 0.0)) - 0.04)
	for c in _cluster_badges:
		var button: Button = c["button"]
		if not bool(c.get("active", false)) or atlas_open or rig_dist > 0.45:
			if button.visible:
				button.visible = false
			continue
		var anchor: Vector3 = c["anchor"]
		if anchor.dot(cam_dir) <= horizon_dot:
			if button.visible:
				button.visible = false
			continue
		var at := _screen_point(cam, anchor)
		if at.x < -1e8:
			if button.visible:
				button.visible = false
			continue
		var size: Vector2 = c.get("size", Vector2.ZERO)
		if size == Vector2.ZERO:
			size = button.get_combined_minimum_size()
			c["size"] = size
		var rect := Rect2(at - Vector2(size.x * 0.5, size.y + 18.0), size)
		var show_c := screen.intersects(rect)
		if button.visible != show_c:
			button.visible = show_c
		if show_c:
			for other in taken:
				if rect.intersects(other.grow(2.0)):
					rect.position.y = other.position.y - size.y - 3.0
			button.position = rect.position
			if button.size != size:
				button.size = size
			taken.append(rect)
	for badge in _unclustered_troubles:
		var button: Button = badge["button"]
		var followed_b: bool = bool(badge.get("followed", false))
		if atlas_open or (rig_dist > 0.32 and not followed_b):
			if button.visible:
				button.visible = false
			continue
		var anchor: Vector3 = badge["anchor"]
		if anchor.dot(cam_dir) <= horizon_dot:
			if button.visible:
				button.visible = false
			continue
		var at := _screen_point(cam, anchor)
		if at.x < -1e8:
			if button.visible:
				button.visible = false
			continue
		var size: Vector2 = badge.get("size", Vector2.ZERO)
		if size == Vector2.ZERO:
			size = button.get_combined_minimum_size()
			badge["size"] = size
		# Tuck the compact cause pip cleanly beside the settlement symbol's upper-right shoulder
		# instead of covering the settlement icon itself.
		var sym_px := MapSymbols.size_px(badge.get("group", {}), screen.size.y) if badge.has("group") else 24.0
		var rect := Rect2(at + Vector2(sym_px * 0.34, -sym_px * 0.90 - size.y * 0.35), size)
		var show_b := screen.intersects(rect)
		if button.visible != show_b:
			button.visible = show_b
		if show_b:
			# Lift overlapping pips in screen space so each can be inspected.
			for other in taken:
				if rect.intersects(other.grow(2.0)):
					rect.position.y = other.position.y - size.y - 3.0
			button.position = rect.position
			if button.size != size:
				button.size = size
			taken.append(rect)
	var show_close_voices: bool = main.region_view.close and rig_dist <= 0.055 and not atlas_open
	for mark in _recurring_marks:
		var button: Button = mark["button"]
		var point := _screen_point(cam, mark["anchor"])
		var show_m: bool = show_close_voices and point.x > -1e8 and screen.has_point(point)
		if not show_m:
			if button.visible:
				button.visible = false
			continue
		var size: Vector2 = mark.get("size", Vector2.ZERO)
		if size == Vector2.ZERO:
			size = button.get_combined_minimum_size()
			mark["size"] = size
		var rect := Rect2(point - size * 0.5, size)
		for other in taken:
			if rect.intersects(other.grow(2.0)):
				rect.position.y = other.position.y - size.y - 3.0
		var ok := screen.intersects(rect)
		if button.visible != ok:
			button.visible = ok
		if ok:
			button.position = rect.position
			taken.append(rect)
	# Pins mark other events that stopped time.
	for pin in _pins:
		var b: Control = pin["button"]
		var pp := _screen_point(cam, pin["anchor"])
		if pp.x < -1e8:
			if b.visible:
				b.visible = false
			continue
		if not b.visible:
			b.visible = true
		var bs: Vector2 = pin.get("size", Vector2.ZERO)
		if bs == Vector2.ZERO:
			bs = b.get_combined_minimum_size()
			pin["size"] = bs
		var brect := Rect2(pp - Vector2(bs.x * 0.5, bs.y + 18.0), bs)
		b.position = brect.position
		if b.size != bs:
			b.size = bs
		taken.append(brect)
	# Wars, peoples drifting apart and salt laid bare, by their places.
	# Cultural drift pills stay hidden from orbit and while Historical Atlas is open so the planet
	# and active civilizations dominate.
	for group_list in [_war_badges, _drift, _deposit_badges, _pass_badges]:
		var is_drift: bool = is_same(group_list, _drift)
		for d in group_list:
			var db: Control = d["badge"]
			if is_drift and (atlas_open or rig_dist > 0.16):
				if db.visible:
					db.visible = false
				continue
			var dp := _screen_point(cam, d["anchor"])
			if dp.x < -1e8:
				if db.visible:
					db.visible = false
				continue
			if not db.visible:
				db.visible = true
			var ds: Vector2 = d.get("size", Vector2.ZERO)
			if ds == Vector2.ZERO:
				ds = db.get_combined_minimum_size()
				d["size"] = ds
			var drect := Rect2(dp - Vector2(ds.x * 0.5, ds.y + 30.0), ds)
			db.position = drect.position
			if db.size != ds:
				db.size = ds
			taken.append(drect)
	# The places' own names come first and keep their symbols clear; a people's name finds room around them.
	_place_names.place(cam, taken)
	# Names next: a people's name matters more than any one voice.
	for n in _names:
		var label: Label = n["label"]
		var p := _screen_point(cam, n["anchor"])
		if p.x < -1e8:
			if label.visible:
				label.visible = false
			continue
		var size: Vector2 = n.get("size", Vector2.ZERO)
		if size == Vector2.ZERO:
			size = label.get_combined_minimum_size()
			n["size"] = size
		var rect := Rect2(p - size * 0.5, size)
		var clash := false
		for r in taken:
			clash = clash or rect.intersects(r.grow(4.0))
		if label.visible == clash:
			label.visible = not clash
		if clash:
			continue
		label.position = rect.position
		taken.append(rect)
	# Voices only at close settlement/valley zoom; they keep clear of names and other indicators.
	if not show_close_voices:
		for v in _voice_labels:
			var panel: Control = v["label"]
			if panel.visible:
				panel.visible = false
		return
	for i in range(_voice_labels.size() - 1, -1, -1):
		var v: Dictionary = _voice_labels[i]
		var panel: Control = v["label"]
		var p := _screen_point(cam, v["anchor"])
		if p.x < -1e8:
			panel.visible = false
			continue
		panel.visible = true
		var size := panel.get_combined_minimum_size()
		var rect := Rect2(p - Vector2(size.x * 0.5, size.y + 14.0), size)
		rect.position.x = clampf(rect.position.x, 8.0, screen.size.x - 8.0 - size.x)
		rect.position.y = clampf(rect.position.y, 90.0, screen.size.y - 90.0 - size.y)
		for pass_i in 4:
			for r in taken:
				if rect.intersects(r.grow(4.0)):
					rect.position.y = r.position.y - size.y - 8.0
		# No room left without covering another card or name: the older voice gives way.
		var blocked := rect.position.y < 90.0
		for r in taken:
			blocked = blocked or rect.intersects(r.grow(2.0))
		panel.visible = not blocked
		if blocked:
			continue
		panel.position = rect.position
		taken.append(rect)


# A point on the planet on the screen, or far off when it is behind the globe or the camera.
# Planetwide sprint: the pointer's ray, for culling what may show near the pointer:
# [origin, direction, radians a pixel at most], or [] when no such bound holds
# bound holds (no camera, or not a perspective one). A pinhole camera's image of directions only
# spreads them (at least f pixels a radian, more off the axis), so a direction more than px / f
# from the pointer's ray never shows within px pixels of it.
static func pointer_ray(cam: Camera3D, screen: Vector2) -> Array:
	if cam == null or cam.projection != Camera3D.PROJECTION_PERSPECTIVE:
		return []
	var size := cam.get_viewport().get_visible_rect().size
	var across := size.x if cam.keep_aspect == Camera3D.KEEP_WIDTH else size.y
	var f := across * 0.5 / tan(deg_to_rad(cam.fov) * 0.5)
	return [cam.project_ray_origin(screen), cam.project_ray_normal(screen), 1.0 / f]


func _screen_point(_cam: Camera3D, at: Vector3) -> Vector2:
	var rig: CameraRig = main.rig
	if rig.behind(at):
		return Vector2(-1e9, -1e9)
	var to_cam := rig.eye() - at
	if at.normalized().dot(to_cam.normalized()) < -0.05:
		return Vector2(-1e9, -1e9)
	return rig.screen_point(at)


# The river tool's preview: where the river would run, and the bed that would dry.
func _sync_river_preview(state: Dictionary) -> void:
	if main.weather_tool != 2:
		if _preview_lines != null and _preview_lines.mesh != null:
			_preview_lines.mesh = null
		_preview_key = ""
		return
	var rp: Dictionary = state.get("river_preview", {})
	if not rp.get("armed", false) or not rp.get("valid", false):
		if _preview_lines != null and _preview_lines.mesh != null:
			_preview_lines.mesh = null
		_preview_key = ""
		_preview_rp_ref = {}
		_preview_fast_key = ""
		return
	var close: bool = main.region_view.close
	var fkey := "%s|%.3f|%.6f" % [str(close), _exaggeration(), _line_dist]
	if is_same(rp, _preview_rp_ref) and fkey == _preview_fast_key:
		return
	_preview_rp_ref = rp
	_preview_fast_key = fkey
	var new_course: PackedVector3Array = rp.get("new_course", PackedVector3Array())
	var old_course: PackedVector3Array = rp.get("old_course", PackedVector3Array())
	var key := "%s|%s|%s" % [str(hash(new_course)), str(hash(old_course)), fkey]
	if key == _preview_key:
		return
	_preview_key = key
	var known: Array = _known()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var lift := 140.0 * _exaggeration() / (_planet_km() * 1000.0)
	for pair in [[old_course, Color(1.0, 0.62, 0.25, 0.95), true], [new_course, Color(0.45, 1.0, 1.0, 1.0), false]]:
		var pts: PackedVector3Array = pair[0]
		if pts.size() < 2:
			continue
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], _chaikin(pts), _exaggeration(), close)
		for k in placed.size():
			placed[k] = placed[k] + placed[k].normalized() * lift
		_ribbon(placed, _line_km(PREVIEW_PX), pair[1], verts, cols, pair[2])
	if verts.is_empty():
		_preview_lines.mesh = null
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_preview_lines.mesh = mesh


# --- Sprint 9: pins where time stopped, and what the pointer is over --------------------------

const HUNGER_MARK := Color(0.95, 0.36, 0.28)
const ROLE_NAMES := ["market", "port", "chief's seat", "crossing", "shrine"]   # towns::Role bits, low to high
const RUIN_RING := Color(0.80, 0.76, 0.68)          # weathered stone, desaturated: unlike a settlement's warm disc or a trouble badge
const RUIN_RING_BURNED := Color(0.62, 0.57, 0.52)   # darker where fire took it
const RUIN_RING_FLOOD := Color(0.72, 0.78, 0.80)    # a little cooler where the water did


# A pin on the land where something stopped time: an icon and a word or two;
# the pointer on it says what happened, a click opens the record.
func add_pin(direction: Vector3, icon: String, title: String, text: String, colour: Color) -> void:
	while _pins.size() >= PINS_SHOWN:
		(_pins[0]["button"] as Node).queue_free()
		_pins.remove_at(0)
	var b := Button.new()
	b.set_meta("pin", true)  # sprint 12: the tip still shows over a pin (review F13)
	b.focus_mode = Control.FOCUS_NONE
	b.mouse_filter = Control.MOUSE_FILTER_STOP
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.06, 0.06, 0.08, 0.72)
	style.border_color = Color(colour, 0.7)
	style.set_border_width_all(1)
	style.set_corner_radius_all(12)
	for st in ["normal", "hover", "pressed", "focus"]:
		var sb: StyleBoxFlat = style.duplicate()
		if st == "hover":
			sb.bg_color = Color(0.12, 0.12, 0.15, 0.95)
		b.add_theme_stylebox_override(st, sb)
	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 6)
	# Sprint 14: the icon alone; its words come with the pointer (the tip, hover_info).
	var ic := UiIcons.view(icon, 16, colour)
	ic.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(ic)
	b.add_child(row)
	row.position = Vector2(6, 3)
	var fit := func(): b.custom_minimum_size = row.get_combined_minimum_size() + Vector2(12, 6)
	row.minimum_size_changed.connect(fit)
	fit.call()
	b.pressed.connect(func(): main.toggle_history())
	_overlay.add_child(b)
	var known: Array = _known()
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([direction]), _exaggeration(), main.region_view.close)
	_pins.append({"button": b, "anchor": placed[0] if placed.size() > 0 else direction, "direction": direction,
		"title": title, "text": text, "colour": colour, "icon": icon, "made_ms": Time.get_ticks_msec(), "ran_ms": -1})


func clear_pins() -> void:
	for p in _pins:
		(p["button"] as Node).queue_free()
	_pins.clear()


# A pin stays while time is stopped, then fades once time has run a while.
func _age_pins() -> void:
	var running: bool = not main.state.get("paused", true)
	var now := Time.get_ticks_msec()
	for i in range(_pins.size() - 1, -1, -1):
		var p: Dictionary = _pins[i]
		if running and int(p["ran_ms"]) < 0:
			p["ran_ms"] = now
		if int(p["ran_ms"]) < 0:
			continue
		var left := PIN_SECONDS * 1000.0 - float(now - int(p["ran_ms"]))
		var b: Control = p["button"]
		if left <= 0.0:
			b.queue_free()
			_pins.remove_at(i)
		elif left < 1500.0:
			b.modulate.a = left / 1500.0


# What is under a point of the screen, in a few words (the HUD shows it by
# the pointer). Empty when nothing of the people's world is there.
func hover_info(screen: Vector2) -> Dictionary:
	var info := _pointed_at(screen)
	set_focus(info.get("focus", {}))
	_set_focus_ruin(info.get("ruin_dir", Vector3.ZERO))
	info.erase("ruin_dir")
	if info.has("focus"):
		info["route"] = true
	info.erase("focus")   # the tip need not carry it
	return info


func _set_focus_ruin(dir: Vector3) -> void:
	if _marks_mat == null:
		return
	var norm := dir.normalized() if dir.length_squared() > 1e-8 else Vector3.ZERO
	if norm.is_equal_approx(_focus_ruin_dir):
		return
	_focus_ruin_dir = norm
	_marks_mat.set_shader_parameter("focus_ruin_on", 1.0 if norm != Vector3.ZERO else 0.0)
	if norm != Vector3.ZERO:
		_marks_mat.set_shader_parameter("focus_ruin_dir", norm)


# A route under the pointer lights up.
# An empty dictionary lets go (the pointer on nothing, or on the interface).
var pinned_focus := {}   # whole-game UI: the route the workspace is about, lit while nothing else is


func _path_hash(path: PackedVector3Array) -> String:
	return str(hash(path))


func _sync_pinned_path() -> Dictionary:
	var pinned: Dictionary = {} if (pinned_focus.is_empty() or main.interface_hidden) else pinned_focus
	var ppath: PackedVector3Array = pinned.get("path", PackedVector3Array())
	var pcolour: Color = pinned.get("colour", FOCUS_COLOUR)
	var pkey := "%s|%s|%.3f" % [_path_hash(ppath), pcolour.to_html(), _exaggeration()]
	if pkey != _pinned_key:
		_pinned_key = pkey
		if _pinned_lines == null:
			_pinned_lines = _line_instance("PinnedFocusLine")
			_pinned_lines.material_override = TradeView.line_material(3)
		_pinned_lines.mesh = TradeView.lit_line(ppath, pcolour, 8.0 * _exaggeration() / (_planet_km() * 1000.0)) if ppath.size() >= 2 else null
	return pinned


func set_focus(focus: Dictionary) -> void:
	var pinned := _sync_pinned_path()
	if focus.is_empty() and pinned.is_empty() and main.region_view.close and not main.interface_hidden:
		var index := int(_river_indices.get(_selected_river, -1))
		var inhabited: PackedByteArray = _river_reaches.get("populated", PackedByteArray())
		if index >= 0 and index < mini(inhabited.size(), _courses.size()) and inhabited[index] != 0:
			focus = {"path": _courses[index], "colour": Color(0.53, 0.88, 1.0, 0.9)}
	if not pinned.is_empty() and not focus.is_empty() and _path_hash(focus.get("path", PackedVector3Array())) == _path_hash(pinned.get("path", PackedVector3Array())):
		focus = {}
	var key := _path_hash(focus.get("path", PackedVector3Array()))
	if key == _focus_key:
		return
	_focus_key = key
	_focus = focus
	_sync_focus_path()


# A line's breadth on the ground for `px` pixels on the screen, at the point looked at. Lines laid
# over the map to be read, not lived on, keep one thin breadth at every height.
func _line_km(px: float) -> float:
	var d: float = main.rig.dist
	return px * 2.0 * d * tan(deg_to_rad(CameraRig.fov_at(d) * 0.5)) * _planet_km() / maxf(get_viewport().get_visible_rect().size.y, 1.0)


# Lays those lines again once the camera has come enough nearer or farther to show in their breadth.
func _keep_lines_thin() -> void:
	var d: float = main.rig.dist
	if absf(log(d / _line_dist)) < 0.12:
		return
	_line_dist = d


func _sync_focus_path() -> void:
	if _focus_lines == null:
		_focus_lines = _line_instance("FocusLine")
		_focus_lines.material_override = TradeView.line_material(4)
	var path: PackedVector3Array = _focus.get("path", PackedVector3Array())
	_focus_lines.mesh = TradeView.lit_line(path, _focus.get("colour", FOCUS_COLOUR), 8.0 * _exaggeration() / (_planet_km() * 1000.0)) if path.size() >= 2 else null


func ruin_at(screen: Vector2) -> Dictionary:
	if main.flat_map_active():
		var z: float = main.flat_map.zoom_scale
		if z < 2.6:
			return {}
		var ruins: Array = main.flat_map.overlay.ruins_cache()
		var best := {}
		var best_d := 12.0
		for m in ruins:
			var sp: Vector2 = main.flat_map.project(m["dir"])
			if sp.x < -1e8:
				continue
			var d := sp.distance_to(screen)
			if d < best_d:
				best_d = d
				best = m["raw"]
		if best.is_empty():
			return {}
		var sh := _flat_settlement_at(screen, best_d)
		return best if sh.is_empty() else {}
	var cam := get_viewport().get_camera_3d()
	var close: bool = main.region_view.close
	# Close up the ruins are where PlacesView drew them; from afar, where their rings are.
	var marks: Array = _site_list if close else _mark_list
	var points := _site_points if close else _mark_points
	if marks.is_empty() or cam == null:
		return {}
	var index := SimCore.nearest_point_on_screen(points, screen, main.rig.view_transform(),
		cam.get_camera_projection(), get_viewport().get_visible_rect().size, cam.near, 15.0 if close else 12.0)
	if index < 0 or index >= marks.size():
		return {}
	var distance := _screen_point(cam, points[index]).distance_to(screen)
	return marks[index] if _nearest_settlement(cam, screen, distance).is_empty() else {}


func _flat_settlement_at(screen: Vector2, max_px := 15.0) -> Dictionary:
	if main == null or main.flat_map == null or main.flat_map.overlay == null:
		return {}
	var z: float = main.flat_map.zoom_scale
	var selected_id: int = main.ui.shell.place_shown() if (main.ui != null and main.ui.shell != null) else -1
	var best_id := -1
	var best_d := max_px
	for s in main.flat_map.overlay.settlements_cache():
		var cell := int(s["cell"])
		var id := int(s["id"])
		if id != selected_id:
			if z < 2.2 and cell < 3:
				continue
			if z < 5.5 and cell < 2:
				continue
			if z < 11.0 and cell in [0, 7]:
				continue
		var sp: Vector2 = main.flat_map.project(s["dir"])
		if sp.x < -1e8:
			continue
		var reach := maxf(max_px, 16.0 if cell >= 4 else (13.0 if cell == 3 else 10.0))
		var d := sp.distance_to(screen)
		if d <= reach and d < best_d:
			best_d = d
			best_id = id
	return {"id": best_id, "dist": best_d} if best_id >= 0 else {}


# The settlement under the pointer: within a few pixels of its place, or of its map symbol's own
# size while the symbol shows (a city's wide mark is as easy to point at as a farm's dot).
func _settlement_at(cam: Camera3D, screen: Vector2, close: bool) -> Dictionary:
	if main.flat_map_active():
		return _flat_settlement_at(screen)
	if close and places and main.rig.dist * _planet_km() < 1.0:
		for id in places.camp_sites:
			var dir: Vector3 = places.camp_sites[id].dir
			if dir.angle_to(main.rig.target) * _planet_km() > 2.0:
				continue
			var at: Vector3 = main.rig.surface_at(dir)
			if not main.rig.behind(at) and main.rig.screen_point(at).distance_to(screen) <= 26.0:
				return {"id": id, "dist": 0.0}
	var reach := 18.0 if close else 12.0
	var hit := _nearest_settlement(cam, screen, 56.0)
	if not hit.is_empty() and float(hit["dist"]) <= reach:
		return hit
	# Low over the ground a place is as wide as its streets, and its hamlets are part of it.
	if close:
		var on := int(main.sim.place_on_ground(main.pick(screen)))
		if on >= 0:
			return {"id": on, "dist": 0.0}
	if hit.is_empty():
		return {}
	var g: Dictionary = main.sim.get_group(int(hit["id"]))
	if g.is_empty():
		return {}
	var cell := MapSymbols.cell_of(g)
	var site := village_site(g)
	var near_km: float = (MapSymbols.NEAR_KM[cell] as Vector2).x
	if main.rig.eye().distance_to(site) * _planet_km() > near_km:   # the symbol is drawn: its own size is the reach
		reach = maxf(reach, MapSymbols.size_px(g, get_viewport().get_visible_rect().size.y) * 0.95)
	return hit if float(hit["dist"]) <= reach else {}


func _nearest_settlement(cam: Camera3D, screen: Vector2, distance: float) -> Dictionary:
	return main.sim.nearest_settlement_on_screen(screen, main.rig.view_transform(),
		cam.get_camera_projection(), get_viewport().get_visible_rect().size, cam.near, distance)


func _pointed_at(screen: Vector2) -> Dictionary:
	var flat: bool = main.flat_map_active()
	if not visible and not flat:
		return {}
	var cam := get_viewport().get_camera_3d()
	if cam == null and not flat:
		return {}
	if not flat:
		for c in _cluster_badges:
			var button: Button = c["button"]
			if button.is_visible_in_tree() and Rect2(button.position, button.size).has_point(screen):
				return c["info"]
		for badge in _trouble_badges.values():
			var button: Button = badge["button"]
			if button.is_visible_in_tree() and Rect2(button.position, button.size).has_point(screen):
				return badge["info"]
	var so: Dictionary = main.state.get("society", {})
	var names := {}
	for q in so.get("peoples", []):
		names[int(q["id"])] = String(q["name"])  # "the Vaikaitan": inside a line
	if not flat:
		for pin in _pins:
			var b: Control = pin["button"]
			if b.is_visible_in_tree() and Rect2(b.position, b.size).has_point(screen):
				return {"icon": pin["icon"], "colour": pin["colour"], "title": pin["title"], "lines": [pin["text"], "Click: the record"]}
		for badges in [_war_badges, _drift, _deposit_badges, _pass_badges]:
			for d in badges:
				var db: Control = d["badge"]
				if db.is_visible_in_tree() and Rect2(db.position, db.size).grow(4.0).has_point(screen):
					return d["info"]
		for v in _voice_labels:
			var mark: Control = v["label"]
			if mark.is_visible_in_tree() and Rect2(mark.position, mark.size).grow(4.0).has_point(screen):
				return {"people": v["people"], "icon": "voices", "title": "“%s”" % v["text"], "lines": ["— " + String(v["by"])]}
	var close: bool = (not flat) and main.region_view.close
	# On the 2D flat thematic map, living settlements take priority over adjacent abandoned ruins
	# so understated ruins never steal hover/click from a living village or city right beside them.
	if not flat:
		var site := ruin_at(screen)
		if not site.is_empty():
			var tip_lines := ruin_lines(site)
			tip_lines.append("Click to read its history")
			return {"icon": "raid" if bool(site.get("burned", false)) else "village", "colour": UiTheme.MUTED,
				"title": ruin_title(site), "lines": tip_lines, "ruin_dir": site.get("direction", Vector3.ZERO)}
	# The nearest settlement within reach of the pointer.
	var hit := _settlement_at(cam, screen, close)
	if not hit.is_empty():
		var g: Dictionary = main.sim.get_group(hit.id)
		if g.is_empty():
			return {}
		var way: int = int(g.get("way", 0))
		var level := int(g.get("level", 2))
		var kind: String = ["Farmsteads", "Hamlet", "Village", "Town", "City", "Great city"][clampi(level, 0, 5)] if way == 1 			else ("Herders' camp" if way == 2 else "Band of foragers")
		if g.has("home"):
			kind = ["", "Mobile band", "Seasonal camp", "Village"][int(g["home"])]
			if int(g["home"]) == PlacesView.Home.VILLAGE and level >= 3:
				kind = ["Town", "City", "Great city"][clampi(level - 3, 0, 2)]
		var people_name: String = names.get(int(g["people"]), "?")
		var pop_text := "%s people" % Part2Hud.num(g["population"])
		var roles := roles_words(int(g.get("roles", 0)))
		var lines: Array = []
		var place_name := String(g.get("name", ""))
		if place_name != "":
			# The title says "Paikain, a city of the Tavi" (names hold "the Tavi"); the line its people and roles.
			lines.append(pop_text + (" · " + roles if roles != "" else ""))
			lines.append(Game.sentence(String(g.get("place", ""))) + Controls.text(" · {rename}: rename"))
		else:
			lines.append("%s of %s · %s" % [kind, people_name, pop_text])
		if float(g.get("hunger", 0.0)) > 0.1:
			lines.append("Hungry now")
		else:
			lines.append("Food for %s ahead" % Part2Hud.months(float(g.get("food_year", 1.0))))
		# Preserve distinct trouble cause & advice directly in the settlement tooltip.
		var t_stage := int(g.get("trouble_stage", 0))
		var t_pid := int(g.get("problem", -1))
		if t_stage in [1, 2] and t_pid >= 0:
			for prob in so.get("problems", []):
				if int(prob.get("id", -1)) == t_pid and int(prob.get("stage", 0)) in [1, 2] and int(prob.get("quiet", 0)) == 0:
					var sev := "Crisis" if t_stage == 2 else "Warning"
					var kname := String(prob.get("kind_name", "")).capitalize()
					var cause_s := String(prob.get("cause", ""))
					lines.append("%s · %s%s" % [sev, kname, (": " + cause_s) if cause_s != "" else ""])
					var adv_s := String(prob.get("advice", ""))
					if adv_s != "":
						lines.append(adv_s)
					break
		if close:
			var living: String = StreetLife.words(main.sim.get_street_readings(PackedInt32Array([int(g["id"])])).get(int(g["id"]), {"condition": 0, "cause": 0, "harvest": false}))
			if living != "":
				lines.append(living)
		if g.has("town_name"):
			lines.append("District of " + String(g.town_name))
		if g.get("above_flood", false):
			lines.append("Homes uphill in this district since year %d" % (Game.part2_year(float(g.get("above_flood_years", 0.0)))))
		lines.append_array(TradeView.living_lines(g))  # Living Resources: their crops, fibre, herds, breeding and sicknesses
		lines.append_array(TradeView.village_lines(g, so, main.sim.get_economy(int(g["id"]))))  # sprint 11: what they make and trade
		return {"site": village_site(g), "group": int(g["id"]), "people": int(g["people"]), "icon": ["forage", "farm", "herd"][clampi(way, 0, 2)],
			"title": ("%s, %s %s of %s" % [place_name, "an" if kind.to_lower().begins_with("a") else "a", kind.to_lower(), people_name]) if place_name != ""
				else Game.sentence(String(g.get("place", ""))), "lines": lines}
	if flat:
		var site := ruin_at(screen)
		if not site.is_empty():
			var tip_lines := ruin_lines(site)
			tip_lines.append("Click to read its history")
			return {"icon": "raid" if bool(site.get("burned", false)) else "village", "colour": UiTheme.MUTED,
				"title": ruin_title(site), "lines": tip_lines, "ruin_dir": site.get("direction", Vector3.ZERO)}
	if Game.settings.show_routes:
		if flat:
			for r in main.flat_map.overlay.routes_cache():
				var pts: PackedVector3Array = r["points"]
				for seg in MapProjection.split_polyline(pts, main.flat_map.center_lon):
					for k in seg.size() - 1:
						var p0: Vector2 = main.flat_map.map_to_screen(seg[k])
						var p1: Vector2 = main.flat_map.map_to_screen(seg[k + 1])
						if Geometry2D.get_closest_point_to_segment(screen, p0, p1).distance_to(screen) < 7.0:
							var tip := _route_info(r.get("contact", {}), names)
							if not tip.is_empty():
								var hot: Color = tip.get("colour", FOCUS_COLOUR)
								tip["focus"] = {"path": pts, "colour": Color(hot.lerp(Color.WHITE, 0.35), 0.92)}
							return tip
			for tr in main.flat_map.overlay.trade_paths_cache().slice(0, 64):
				var pts: PackedVector3Array = tr["points"]
				for seg in MapProjection.split_polyline(pts, main.flat_map.center_lon):
					for k in seg.size() - 1:
						var p0: Vector2 = main.flat_map.map_to_screen(seg[k])
						var p1: Vector2 = main.flat_map.map_to_screen(seg[k + 1])
						if Geometry2D.get_closest_point_to_segment(screen, p0, p1).distance_to(screen) < 7.0:
							var ga: Dictionary = main.sim.get_group(int(tr["from"]))
							var gb: Dictionary = main.sim.get_group(int(tr["to"]))
							var na := GameShell.name_of(ga)
							var nb := GameShell.name_of(gb)
							return {"icon": "trade", "colour": tr["colour"], "title": "%s – %s" % [na, nb],
								"lines": ["Trade route · click to inspect"], "pair_a": int(tr["from"]), "pair_b": int(tr["to"]),
								"pair_points": pts, "focus": {"path": pts, "colour": Color((tr["colour"] as Color).lerp(Color.WHITE, 0.35), 0.92)}}
		else:
			# Sprint 11: a trade route under the pointer.
			var trade_tip: Dictionary = trade.hover_info(screen, cam, so)
			if not trade_tip.is_empty():
				return trade_tip
			# A route under the pointer.
			for r in _route_lines:
				var pts: PackedVector3Array = r["points"]
				var prev := Vector2(-1e9, -1e9)
				for k in pts.size():
					var p := _screen_point(cam, pts[k])
					if p.x > -1e8 and prev.x > -1e8 and Geometry2D.get_closest_point_to_segment(screen, prev, p).distance_to(screen) < 7.0:
						var tip := _route_info(r.get("contact", {}), names)
						if not tip.is_empty():
							var hot: Color = tip.get("colour", FOCUS_COLOUR)
							tip["focus"] = {"path": pts, "colour": Color(hot.lerp(Color.WHITE, 0.35), 0.92)}
						return tip
					prev = p
	# Towns and Cities: a volcano, or a fault that broke, by its name.
	var sight := _ground_sight_at(screen)
	if not sight.is_empty():
		var lines: Array = []
		if sight.get("stirring", false):
			lines.append("Its signs are showing")
		var since := float(sight.get("since_years", -1.0))
		if since >= 0.0:
			lines.append(("Last erupted %s ago" if sight.get("eruption", false) else "Last broke %s ago") % Part2Hud.count(int(since), "year"))
		lines.append(Controls.text("{rename}: rename"))
		return {"icon": "volcano", "colour": Color(1.0, 0.62, 0.35), "title": Game.sentence(String(sight.get("name", ""))), "lines": lines}
	# Ground the player reshaped (sprint 10).
	var land_tip := land_info(main.pick(screen))
	if not land_tip.is_empty():
		return land_tip
	return {}


func _route_info(c: Dictionary, names: Dictionary) -> Dictionary:
	if c.is_empty():
		return {}
	var a: String = names.get(int(c["a"]), "?")
	var b: String = names.get(int(c["b"]), "?")
	var state_i: int = clampi(int(c["state"]), 0, 2)
	var war: bool = c.get("war", false)
	var title: String = "War" if war else ["They have met", "Trade", "Raids"][state_i]
	var days := maxi(1, int(round(float(c["cost"]))))
	var lines: Array = ["%s and %s · %d %s apart" % [Game.sentence(a), b, days, "day" if days == 1 else "days"]]
	var goods: Array = []
	if c.get("salt_ab", false):
		goods.append("salt to " + b)
	if c.get("salt_ba", false):
		goods.append("salt to " + a)
	if float(c.get("food_ab", 0.0)) >= 1.0:
		goods.append("food to " + b)
	if float(c.get("food_ba", 0.0)) >= 1.0:
		goods.append("food to " + a)
	if not goods.is_empty():
		lines.append(", ".join(goods))
	if int(c.get("threat", 0)) > 0:
		lines.append("Raiders may come")
	var colour := Color(1.0, 0.42, 0.32) if war or state_i == 2 else (Color(1.0, 0.82, 0.45) if state_i == 1 else UiTheme.MUTED)
	return {"icon": "war" if war else ["met", "trade", "raid"][state_i], "colour": colour, "title": title, "lines": lines}


# --- Sprint 9: a people drifting apart -------------------------------------------------------

var _drift: Array = []            # [{badge: Control, anchor: Vector3, info: Dictionary}]
var _drift_key := ""
var _drift_fast_key := ""


# Villages out of touch with the rest of their people that already live
# differently get a mark over them: the parting sign beside what differs (a
# way of life, salt, a remembered habit). The pointer on it says since when.
func _sync_drift(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	if so.has("drifting_key"):
		var fkey := "%d|%s|%.3f" % [int(so["drifting_key"]), str(main.region_view.close), _exaggeration()]
		if fkey == _drift_fast_key:
			return
		_drift_fast_key = fkey
	var drifting: Array = main.sim.get_drifting_groups() if so.drifting_group_count > 0 else []
	drifting.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
	# One mark a drifting cluster: the biggest village, none within 400 km of another.
	var leads: Array = []
	for g in drifting:
		var near := false
		for l in leads:
			near = near or (g["direction"] as Vector3).angle_to(l["direction"]) * _planet_km() < 400.0
		if not near:
			leads.append(g)
	var key := "%s|" % str(main.region_view.close)
	for g in leads:
		key += "%d:%d|" % [int(g["id"]), int(g["divergence"])]
	if key == _drift_key:
		return
	_drift_key = key
	for d in _drift:
		(d["badge"] as Node).queue_free()
	_drift.clear()
	var names := {}
	var ways := {}
	for p in so.get("peoples", []):
		names[int(p["id"])] = String(p["name"])
		ways[int(p["id"])] = String(p.get("way_name", ""))
	var known: Array = _known()
	for g in leads:
		var bits: int = int(g["divergence"])
		var row := HBoxContainer.new()
		row.mouse_filter = Control.MOUSE_FILTER_IGNORE
		row.add_theme_constant_override("separation", 2)
		var col := people_colour(int(g["people"])).lightened(0.25)
		row.add_child(UiIcons.view("split", 14, col))
		if bits & 1:
			row.add_child(UiIcons.view(["forage", "farm", "herd"][clampi(int(g.get("way", 0)), 0, 2)], 14, col))
		if bits & 2:
			row.add_child(UiIcons.view("salt", 14, col))
		if bits & 4:
			row.add_child(UiIcons.view("village", 14, col))
		var panel := PanelContainer.new()
		panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var style := StyleBoxFlat.new()
		style.bg_color = Color(0.07, 0.06, 0.05, 0.58)
		style.border_color = Color(col, 0.45)
		style.set_border_width_all(1)
		style.set_corner_radius_all(9)
		style.set_content_margin_all(3)
		panel.add_theme_stylebox_override("panel", style)
		panel.add_child(row)
		_overlay.add_child(panel)
		var lines: Array = ["Out of touch with the rest of %s since year %d" % [names.get(int(g["people"]), "their people"),
			Game.part2_year(float(g["apart_since"]))]]
		var what: Array = []
		if bits & 1:
			what.append("their way of life")
		if bits & 2:
			what.append("their salt")
		if bits & 4:
			what.append("where they build")
		lines.append("Living differently (%s) since year %d" % [", ".join(what), Game.part2_year(float(g["diverged_since"]))])
		lines.append(Controls.text("The record ({record}) tells of it"))
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([g["direction"]]), _exaggeration(), main.region_view.close)
		_drift.append({"badge": panel, "anchor": placed[0] if placed.size() > 0 else (g["direction"] as Vector3),
			"info": {"icon": "split", "colour": col, "title": "Drifting apart", "lines": lines}})


# --- Sprint 9: war ---------------------------------------------------------------------------

var _war_lines: MeshInstance3D
var _war_badges: Array = []       # [{badge: Control, anchor: Vector3, info: Dictionary}]
var _war_key := ""
const WAR_RED := Color(1.0, 0.30, 0.24)


# While a war lasts: the land both peoples work (what they fight over) ringed
# in red, breathing; a mark at its middle with both peoples' colours. The
# ring shrinks as one side's villages leave. The pointer on the mark says
# since when, what it is fought over, the dead, and which side is stronger.
func _sync_war(state: Dictionary) -> void:
	if _war_lines == null:
		_war_lines = _shader_mesh_instance("WarLines", _war_mat)
	var so: Dictionary = state.get("society", {})
	var close: bool = main.region_view.close
	var contacts_src: Array = so.get("contacts", [])
	if so.has("war_count") and int(so["war_count"]) == 0 and is_same(contacts_src, _war_contacts_ref) \
			and _war_badges.is_empty() and _war_lines.mesh == null:
		return
	if so.has("contacts_key"):
		var fkey := "%d|%s|%.3f|%d" % [int(so["contacts_key"]), str(close), _exaggeration(), int(so.get("land_use_key", 0))]
		if fkey == _war_fast_key and is_same(contacts_src, _war_contacts_ref):
			return
		_war_fast_key = fkey
		_war_contacts_ref = contacts_src
	var wars: Array = []
	for c in contacts_src:
		if c.get("war", false) and c.get("current", true):
			wars.append(c)
	var key := "%s|%.3f|" % [str(close), _exaggeration()]
	for c in wars:
		key += "%d-%d:%d:%d:%d:%d|" % [c["a"], c["b"], int(c["war_cells"]), int(c["war_seasons"]),
			int(float(c["war_deaths_a"]) / 50.0), int(float(c["war_deaths_b"]) / 50.0)]
	if key == _war_key:
		return
	_war_key = key
	for d in _war_badges:
		(d["badge"] as Node).queue_free()
	_war_badges.clear()
	if wars.is_empty():
		_war_lines.mesh = null
		return
	var known: Array = _known()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var uvs := PackedVector2Array()
	var uv2s := PackedVector2Array()
	var lift := 25.0 * _exaggeration() / (_planet_km() * 1000.0)
	var w_km := 5.0 if close else 15.0
	var names := {}
	for p in so.get("peoples", []):
		names[int(p["id"])] = String(p["name"])
	for c in wars:
		var ea: PackedVector3Array = c.get("war_edge_a", PackedVector3Array())
		var eb: PackedVector3Array = c.get("war_edge_b", PackedVector3Array())
		var ein: PackedVector3Array = c.get("war_edge_inside", PackedVector3Array())
		var wp := PackedInt32Array()
		wp.resize(ea.size())
		wp.fill(0)
		var chains := _chain_border_polylines(ea, eb, ein, wp, 0.06)
		var all_dirs := PackedVector3Array()
		var spans: Array = []
		for ch in chains:
			var pts: PackedVector3Array = ch["points"]
			for pass_i in 3:
				pts = _soften_border(pts, ch["closed"])
			spans.append([all_dirs.size(), pts.size()])
			all_dirs.append_array(pts)
		if not all_dirs.is_empty():
			var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], all_dirs, _exaggeration(), close)
			for sp in spans:
				var poly := PackedVector3Array()
				poly.resize(sp[1])
				for k in sp[1]:
					var p := placed[sp[0] + k]
					poly[k] = p + p.normalized() * lift
				_uv_ribbon(poly, w_km, WAR_RED, Vector2.ZERO, verts, cols, uvs, uv2s)
		# The mark: crossed spears between the two peoples' colours.
		var row := HBoxContainer.new()
		row.mouse_filter = Control.MOUSE_FILTER_IGNORE
		row.add_theme_constant_override("separation", 4)
		for id in [int(c["a"]), int(c["b"])]:
			var sw := UiIcons.view("", 14)
			sw.fill = people_colour(id)
			sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			row.add_child(sw)
			if id == int(c["a"]):
				row.add_child(UiIcons.view("war", 24, WAR_RED))
		var panel := PanelContainer.new()
		panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var style := StyleBoxFlat.new()
		style.bg_color = Color(0.08, 0.03, 0.03, 0.88)
		style.border_color = WAR_RED
		style.set_border_width_all(2)
		style.set_corner_radius_all(14)
		style.set_content_margin_all(5)
		panel.add_theme_stylebox_override("panel", style)
		panel.add_child(row)
		_overlay.add_child(panel)
		var na: String = names.get(int(c["a"]), "?")
		var nb: String = names.get(int(c["b"]), "?")
		var sa: float = c.get("war_strength_a", 0.0)
		var sb: float = c.get("war_strength_b", 0.0)
		var front := "evenly matched on the shared land"
		if sa > 1.3 * sb:
			front = "%s are the stronger on the shared land" % na
		elif sb > 1.3 * sa:
			front = "%s are the stronger on the shared land" % nb
		var lines: Array = [
			"%s and %s, since year %d" % [Game.sentence(na), nb, Game.part2_year(float(c["war_since"]))],
			"Fought over %s that feed %s (%d at first)" % [Part2Hud.count(int(c["war_cells"]), "district"), Part2Hud.num(c["war_stake"]), int(c["war_cells_start"])],
			Game.sentence(front),
			"Dead: %s of %s, %s of %s" % [Part2Hud.num(c["war_deaths_a"]), na, Part2Hud.num(c["war_deaths_b"]), nb],
		]
		if int(c["war_left_a"]) + int(c["war_left_b"]) > 0:
			lines.append("Villages left: %d of %s, %d of %s" % [int(c["war_left_a"]), na, int(c["war_left_b"]), nb])
		lines.append(Controls.text("The record ({record}) tells how it began"))
		var at: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([c["war_place"]]), _exaggeration(), close)
		_war_badges.append({"badge": panel, "anchor": at[0] if at.size() > 0 else (c["war_place"] as Vector3),
			"info": {"icon": "war", "colour": WAR_RED, "title": "War", "lines": lines}})
	_war_lines.mesh = _uv_mesh_of(verts, cols, uvs)


# The ring breathes while the war lasts (still with reduced motion).
func _breathe_war() -> void:
	if _war_lines == null or _war_lines.mesh == null or _war_mat == null:
		return
	var k := 1.0 if UiMotion.reduced() else 0.85 + 0.15 * sin(Time.get_ticks_msec() / 1000.0 * TAU * 0.6)
	_war_mat.set_shader_parameter("opacity_scale", k)


# --- Sprint 10: the land's two tools ---------------------------------------------------------

var _land_lines: MeshInstance3D
var _land_key := ""
var _land_serial_seen := -1
var _pass_badges: Array = []      # where a pass would bring two places nearer, while that tool is held to open one
var _deposit_badges: Array = []   # [{badge: Control, anchor: Vector3, info: Dictionary}]
var _deposit_key := ""
const RAISED := Color(0.98, 0.80, 0.46)
const LOWERED := Color(0.58, 0.82, 1.0)
const SALT := Color(0.96, 0.97, 1.0)


# Ground the player reshaped carries no mark: the relief and the contour
# lines show what changed, and the pointer over it says how (land_info).
# While the brush is armed, the districts it would move are outlined (the
# centre brightest); while the salt tool is armed, the district under the
# pointer, green where salt lies and red where it doesn't. Salt laid bare: a white crystal mark.
func _sync_land_tools(state: Dictionary) -> void:
	if _land_lines == null:
		_land_lines = _line_instance("LandTools")
	var so: Dictionary = state.get("society", {})
	var close: bool = main.region_view.close
	var sp: Dictionary = state.get("shape_preview", {})
	var vp: Dictionary = state.get("reveal_preview", {})
	var shape_on: bool = main.weather_tool == main.SHAPE_TOOL and sp.get("armed", false) and main.rain_hover != Vector3.ZERO
	var reveal_on: bool = main.weather_tool == main.REVEAL_TOOL and vp.get("armed", false) and main.rain_hover != Vector3.ZERO
	var key := "%d|%s|%.3f" % [int(so.get("land_serial", 0)), str(close), _exaggeration()]
	if shape_on:
		key += "|s%s%s%s" % [str(sp.get("direction", Vector3.ZERO)), str(sp.get("valid", false)), str(sp.get("raise", true))]
	if reveal_on:
		key += "|r%s%s" % [str(vp.get("direction", Vector3.ZERO)), str(vp.get("valid", false))]
	# Sprint 11 (playtest): with the salt tool armed, every place it would accept, marked before one is picked.
	var hint_on: bool = main.weather_tool == main.REVEAL_TOOL and vp.get("armed", false)
	var sites: Array = _pass_sites(state)
	if not sites.is_empty() or not _pass_badges.is_empty():
		key += "|p%d|%.5f" % [hash(sites), _line_dist]
	if hint_on:
		key += "|h%d" % (vp.get("eligible", PackedVector3Array()) as PackedVector3Array).size()
	_sync_deposits(so, close)
	_land_tools_dirty = false
	_land_tools_close = close
	if key == _land_key:
		return
	_land_key = key
	var known: Array = _known()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var lift := 60.0 * _exaggeration() / (_planet_km() * 1000.0)
	var loop := func(centre: Vector3, span: float, col: Color, width_km: float) -> void:
		var frame := RegionView.frame_at(centre)
		var fine := PackedVector3Array()
		for k in 40:
			var a := TAU * k / 40.0
			var r := span * (1.0 + 0.055 * sin(3.0 * a + centre.x * 91.0) + 0.04 * cos(5.0 * a + centre.z * 43.0))
			fine.append((centre + (frame[1] * sin(a) + frame[2] * cos(a)) * r).normalized())
		fine.append(fine[0])
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], fine, _exaggeration(), close)
		for i in placed.size():
			placed[i] = placed[i] + placed[i].normalized() * lift
		_ribbon(placed, width_km, col, verts, cols, false)
	var outline := func(corners: PackedVector3Array, col: Color, width_km: float) -> void:
		if corners.size() < 3:
			return
		# A tool indicates the affected locality with a soft irregular loop.
		var centre := Vector3.ZERO
		for corner in corners:
			centre += corner
		centre = centre.normalized()
		loop.call(centre, centre.angle_to(corners[0]) * 0.84, col, width_km)
	for site in sites:
		# The ridge a pass would open, and the way it would make between two places.
		loop.call(site["direction"], 17.0 / _planet_km(), PASS_SITE, _line_km(PREVIEW_PX))
		for end: Vector3 in [site["a_direction"], site["b_direction"]]:
			var way := PackedVector3Array()
			for k in 33:
				way.append((site["direction"] as Vector3).slerp(end, k / 32.0))
			var laid: PackedVector3Array = main.sim.surface_points(known[0], known[1], way, _exaggeration(), close)
			for i in laid.size():
				laid[i] += laid[i].normalized() * lift * 2.0
			_ribbon(laid, _line_km(PREVIEW_PX * 0.6), Color(PASS_SITE, 0.7), verts, cols, true)
	_sync_pass_badges(sites, known, close)
	if shape_on:
		var corners: Array = sp.get("corners", [])
		var col: Color = (RAISED if sp.get("raise", true) else LOWERED) if sp.get("valid", false) else HUNGER_MARK
		for i in corners.size():
			outline.call(corners[i], Color(col, 1.0 if i == 0 else 0.7), (1.6 if i == 0 else 0.9) * (1.0 if close else 2.0))
	if hint_on:
		for corners in vp.get("eligible_corners", []):
			outline.call(corners, Color(SALT, 0.75), 0.9 if close else 2.2)
	if reveal_on and vp.has("corners"):
		var col := Color(0.55, 1.0, 0.62) if vp.get("valid", false) else (UiTheme.MUTED if vp.get("already", false) else HUNGER_MARK)
		outline.call(vp["corners"], Color(col, 0.95), 1.4 if close else 2.6)
	if verts.is_empty():
		_land_lines.mesh = null
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_land_lines.mesh = mesh


# Where a pass would matter (pass_sites): only while the tool is held to open one.
func _pass_sites(state: Dictionary) -> Array:
	var pp: Dictionary = state.get("power_preview", {})
	if main.weather_tool != main.PASS_TOOL or not main.pass_open or not pp.get("armed", false):
		return []
	return pp.get("sites", [])


static func pass_saving(site: Dictionary) -> String:
	var before := float(site["before"])
	return ("no way → %s" if before < 0.0 else str(roundi(before)) + " → %s") % Part2Hud.count(maxi(1, roundi(float(site["after"]))), "day")


func _sync_pass_badges(sites: Array, known: Array, close: bool) -> void:
	for d in _pass_badges:
		(d["badge"] as Node).queue_free()
	_pass_badges.clear()
	for site in sites:
		var panel := PanelContainer.new()
		panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var style := StyleBoxFlat.new()
		style.bg_color = Color(0.06, 0.06, 0.08, 0.86)
		style.border_color = Color(PASS_SITE, 0.85)
		style.set_border_width_all(1)
		style.set_corner_radius_all(8)
		style.set_content_margin_all(5)
		panel.add_theme_stylebox_override("panel", style)
		var words := Label.new()
		words.text = "%s – %s\n%s" % [site["a"], site["b"], pass_saving(site)]
		words.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		words.add_theme_font_size_override("font_size", 13)
		panel.add_child(words)
		_overlay.add_child(panel)
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([site["direction"]]), _exaggeration(), close)
		_pass_badges.append({"badge": panel, "anchor": placed[0] if placed.size() > 0 else site["direction"],
			"info": {"icon": "sculpt", "colour": PASS_SITE, "title": "A pass here would shorten a way",
				"lines": ["%s and %s: %s" % [site["a"], site["b"], pass_saving(site)]]}})


func _sync_deposits(so: Dictionary, close: bool) -> void:
	var deposits: Array = so.get("deposits", [])
	var key := "%s|%d|" % [str(close), int(so.get("land_serial", 0))]
	for d in deposits:
		key += "%d:%d|" % [int(d["id"]), int(d["use_record"])]
	if key == _deposit_key:
		return
	_deposit_key = key
	for d in _deposit_badges:
		(d["badge"] as Node).queue_free()
	_deposit_badges.clear()
	var known: Array = _known()
	for d in deposits:
		var panel := PanelContainer.new()
		panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var style := StyleBoxFlat.new()
		style.bg_color = Color(0.06, 0.06, 0.08, 0.8)
		style.border_color = Color(SALT, 0.85)
		style.set_border_width_all(1)
		style.set_corner_radius_all(12)
		style.set_content_margin_all(3)
		panel.add_theme_stylebox_override("panel", style)
		panel.add_child(UiIcons.view("salt", 18, SALT))
		_overlay.add_child(panel)
		var lines: Array = ["Laid bare in year %d" % (Game.part2_year(float(d["years"]))),
			"A closed hollow %d m deep: %d mm of rain a year, %d mm could evaporate" % [int(round(float(d["hollow_m"]))),
				int(round(float(d["rain_mm"]))), int(round(float(d["pet_mm"])))]]
		if int(d["use_record"]) >= 0:
			lines.append("A village beside it uses it (the record, Y, tells when)")
		else:
			lines.append("No village beside it uses it yet (checked every year)")
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([d["direction"]]), _exaggeration(), close)
		_deposit_badges.append({"badge": panel, "anchor": placed[0] if placed.size() > 0 else (d["direction"] as Vector3),
			"info": {"icon": "salt", "colour": SALT, "title": "Salt laid bare", "lines": lines}})


# What the pointer says over ground the player reshaped: how much, when,
# what it changed, and what came of it (or that nothing has yet).
func land_info(at: Vector3) -> Dictionary:
	if at == Vector3.ZERO:
		return {}
	var so: Dictionary = main.state.get("society", {})
	var changed: Array = so.get("land_changed", [])
	if changed.is_empty():
		return {}
	var cell: int = main.sim.cell_at(at)
	var here: Dictionary = {}
	for c in changed:
		if int(c["cell"]) == cell:
			here = c
	if here.is_empty():
		return {}
	var delta: float = float(here["delta_m"])
	var lines: Array = ["%s by %d m: now %d m above the sea" % ["Raised" if delta > 0.0 else "Cut down", int(round(absf(delta))),
		int(round(float(here["elevation_m"])))]]
	var route := false
	var settled := false
	var first := -1.0
	var days_before := -1.0
	var days_after := -1.0
	var dir: Vector3 = here["direction"]
	for e in so.get("land_edits", []):
		if (e["direction"] as Vector3).angle_to(dir) * _planet_km() > 60.0:
			continue
		if first < 0.0:
			first = float(e["years"])
			days_before = float(e["days_before"])
		days_after = float(e["days_after"])
		route = route or int(e["route_record"]) >= 0
		settled = settled or int(e["settle_record"]) >= 0
	if first >= 0.0:
		lines[0] += " (from year %d)" % (Game.part2_year(first))
	if days_before >= 0.0 and absf(days_after - days_before) >= 0.05:
		lines.append("Crossing its centre: %.1f days, was %.1f" % [days_after, days_before])
	if route:
		lines.append("A route between peoples now runs through it (the record, Y)")
	if settled:
		lines.append("A village was founded on it (the record, Y)")
	if not route and not settled:
		lines.append("No route or new village has used it yet (checked every year)")
	return {"icon": "sculpt", "colour": RAISED if delta > 0.0 else LOWERED, "title": "Ground you reshaped", "lines": lines}
