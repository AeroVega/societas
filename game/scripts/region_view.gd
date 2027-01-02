# The land the species knows across the whole globe, streamed close up on a
# cube-sphere quadtree (levels 3..16) built by the core (SimCore.select_terrain_tiles /
# build_terrain_tile_arrays) with seeded detail that depends only on the place.
# Terrain streams over all land and the sea beside it, known or not: the camera may come down
# anywhere. What the people know decides only what stands on it (places, routes, voices, land
# tools: `close`) and how the land is washed: unknown land is uncharted (see region_haze).
class_name RegionView
extends Node3D

const EXAGGERATION := 1.0     # relief close up: true to scale, the same number as buildable::kCloseRelief (from orbit 30; CameraRig.exaggeration_at)
const MIN_DIST := CameraRig.MIN_DIST
# Close detail comes on below CLOSE_IN over known land and goes off above
# CLOSE_OUT (or over unknown land); haze, light and clouds follow distance.
const CLOSE_IN := 0.16
const CLOSE_OUT := 0.2
const NEAR_TOP := 0.5
const TILES_TO := 0.62          # above this the globe's own surface shows (Part 1: TILES_TO_SHAPING) ...
const TILES_TO_SHAPING := 0.42
const TILES_SLACK := 0.08       # ... once the tiles have shown, a little higher
const TILES_IN_S := 0.7         # the one dissolves into the other over this
const MAX_IN_FLIGHT := 8
const MAX_INSTALLS_PER_FRAME := 2
const FINER_LEVELS := 3          # how much finer the tiles may be that stand in for one that is not built yet
const AHEAD_IN_FLIGHT := 14       # and while a flight says where it is going (ahead)
const AHEAD_INSTALLS := 7
const COVER_W := 384
const COVER_H := 64

var main: Node
var close := false              # camera is low over known land: layers show close detail
var low := false                # camera is low over any land: natural close detail (scenery, rivers) shows
var center := Vector3.UP        # species homeland direction (legacy anchor for film/benchmarks)
var radius_km := 350.0
var _shown := false
var _terrain_vis := false
var _tiles_in := 0.0            # how far the tiles have dissolved in over the globe's own surface, 0..1
var _initialized := false
var _dim_sent := -1.0
var _ring_sent := -1.0
var _near_sent := -1.0
var _tile_shadows := true
var _shadow_cam_pos := Vector3(1e9, 0.0, 0.0)
var _shadow_dist_sent := -1.0
# The relief's exaggeration what stands on the land is placed for.
var placed_exaggeration := Globe.EXAGGERATION
var _terrain: Node3D
var _tiles: Array[MeshInstance3D] = []
var _tile_entries: Array[Dictionary] = []
var _tile_indices := {}         # stitch_mask -> PackedInt32Array
var _material: ShaderMaterial
var _interior_material: ShaderMaterial
var _close_material: ShaderMaterial
var _near_material: ShaderMaterial
var _mat_cam_pos := Vector3(1e9, 0.0, 0.0)
var _overlay := 0
var _built_for := ""
var side := 0                   # vertices across an active terrain tile
var _generation := 0            # bumped by forget(): a new or loaded planet
var mesh_vertex_count := 0
var terrain_revision := 0

var _grid_generation := -1
var _land_serial := -1
var _tile_side_cur := 0
var _cache := {}                # int key -> tile entry Dict
var _in_flight := {}            # int key -> worker task Dict
var _completed: Array = []
var _free_nodes: Array[MeshInstance3D] = []
var _active_nodes := {}         # int key -> MeshInstance3D
var _node_morph := {}           # MeshInstance3D instance_id -> last sent tile_morph Vector3
var _l6_active := {}            # Vector3i(face, tx, ty) -> stitch mask
var _upgraded_l6: Array = []    # Array[Vector3i]
var _drawn_signature := ""
var _ground_keys := {}  # subtree signatures for notifying PlacesView when an L6 subtree changes
var _ground_leaves := {}  # drawn leaf key -> hash([k, smask]); avoids invalidating unrelated siblings in a subtree
var tile_builds := 0
var tiles_installed := 0
var _waiting := false
var _frame_tick := 0
var _cover_img: Image

var _ground_serial := -1
var _ground_bound := false
var _course_serial := -1
var _ground_version := -1
var _streamed_shaping := -1     # 1: the tiles are Part 1's, 0: Part 2's
var _revisions := {}            # tile key -> how often its ground has changed (SimCore.tile_revisions)
var _revisions_for := []
var _ground_seen := []          # _ground_now as the drawn tiles were last checked against it
var _refresh := {}              # tiles being drawn again: key -> true until the last of them is built
var _refreshed: Array[Dictionary] = []  # and those ready, put in together so neighbours keep one edge
var _ground_asked_ms := 0
var _farm_layout_bound := {}     # material instance_id -> tex instance_id (avoids redundant Vulkan descriptor rebuilds)
var _people_look_bound := {}     # material instance_id -> tex instance_id
var _river_state_bound: ImageTexture = null
var ahead: Array = []             # where the camera is about to be, soonest first (LifeFlight.view): its tiles are built on the way
var _coming: Array = []           # those the cache still lacks


func setup(main_node: Node) -> void:
	main = main_node
	_material = ShaderMaterial.new()
	_material.shader = _terrain_shader()
	_interior_material = ShaderMaterial.new()
	_interior_material.shader = _interior_terrain_shader()
	_close_material = ShaderMaterial.new()
	_close_material.shader = _close_terrain_shader()
	_near_material = ShaderMaterial.new()
	_near_material.shader = _near_terrain_shader()
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("mesh_exaggeration", EXAGGERATION)
		m.set_shader_parameter("aerial_detail", GraphicsQuality.level() == GraphicsQuality.HIGH)
	_terrain = Node3D.new()
	_terrain.name = "KnownTerrain"
	_terrain.hide()
	add_child(_terrain)
	_stand_in()
	main.globe.add_surface_material(_material)
	main.globe.add_surface_material(_interior_material)
	main.globe.add_surface_material(_close_material)
	main.globe.add_surface_material(_near_material)
	_cover_img = Image.create_empty(COVER_W, COVER_H, false, Image.FORMAT_R8)
	Game.settings_changed.connect(_on_settings_changed)


# The graphics driver builds what a surface needs when a tile first wears it, and on a machine that
# has never run the game that stopped the first way down to the land for up to three seconds at a
# time. So one triangle, laid out as a tile is, wears each of the land's materials from the
# start, on no layer a camera sees: the renderer builds for it on its worker threads meanwhile.
func _stand_in() -> void:
	var mesh := corner_mesh()
	for m in [_material, _interior_material, _close_material, _near_material]:
		var it := MeshInstance3D.new()
		it.mesh = mesh
		it.material_override = m
		it.layers = 0
		add_child(it)


static func corner_mesh() -> ArrayMesh:
	var zero := PackedFloat32Array([0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
	var zero2 := PackedByteArray()
	zero2.resize(3 * 4)
	var corner := []
	corner.resize(Mesh.ARRAY_MAX)
	corner[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP])
	corner[Mesh.ARRAY_NORMAL] = PackedVector3Array([Vector3.BACK, Vector3.BACK, Vector3.BACK])
	corner[Mesh.ARRAY_CUSTOM0] = zero
	corner[Mesh.ARRAY_CUSTOM1] = zero
	corner[Mesh.ARRAY_CUSTOM2] = zero2
	corner[Mesh.ARRAY_COLOR] = PackedColorArray([
		Color(0.5, 0.5, 1.0, 0.0), Color(0.5, 0.5, 1.0, 0.0), Color(0.5, 0.5, 1.0, 0.0)
	])
	corner[Mesh.ARRAY_TEX_UV] = PackedVector2Array([Vector2.ZERO, Vector2.ZERO, Vector2.ZERO])
	return _laid_out(corner, PackedInt32Array([0, 1, 2]))


static func _tile_morph_for(level: int, split_factor: float, finer_mask: int) -> Vector3:
	if level <= 3:
		return Vector3.ZERO
	var span_p := PI * 0.5 / float(1 << (level - 1))
	if level <= 6:
		var d_split := split_factor * span_p
		return Vector3(d_split * 0.68, d_split * 1.02, float(finer_mask))
	return Vector3(span_p * 1.35, span_p * 2.35, float(finer_mask))


# Keep both map and true-colour resources alive. With load(), changing maps
# released the last reference and the renderer rebuilt the same shaders on return.
func _terrain_shader() -> Shader:
	if GraphicsQuality.level() == GraphicsQuality.LOW:
		return preload("res://assets/shaders/region_plain.gdshader")
	if _overlay == 0:
		return preload("res://assets/shaders/region_true.gdshader")
	return preload("res://assets/shaders/region.gdshader")


func _interior_terrain_shader() -> Shader:
	if GraphicsQuality.level() == GraphicsQuality.LOW:
		return preload("res://assets/shaders/region_plain_interior.gdshader")
	if _overlay == 0:
		return preload("res://assets/shaders/region_true_interior.gdshader")
	return preload("res://assets/shaders/region_interior.gdshader")


func _close_terrain_shader() -> Shader:
	if GraphicsQuality.level() == GraphicsQuality.LOW:
		return preload("res://assets/shaders/region_plain_interior.gdshader")
	if _overlay == 0:
		return preload("res://assets/shaders/region_true_close.gdshader")
	return preload("res://assets/shaders/region_interior.gdshader")


func _near_terrain_shader() -> Shader:
	if GraphicsQuality.level() == GraphicsQuality.LOW:
		return preload("res://assets/shaders/region_plain_interior.gdshader")
	if _overlay == 0:
		return preload("res://assets/shaders/region_true_near.gdshader")
	return preload("res://assets/shaders/region_interior.gdshader")


func set_overlay(index: int) -> void:
	if _overlay == index:
		return
	_overlay = index
	if _material != null:
		var shader := _terrain_shader()
		if _material.shader != shader:
			_material.shader = shader
	if _interior_material != null:
		var interior := _interior_terrain_shader()
		if _interior_material.shader != interior:
			_interior_material.shader = interior
	if _close_material != null:
		var close_sh := _close_terrain_shader()
		if _close_material.shader != close_sh:
			_close_material.shader = close_sh
	if _near_material != null:
		var near_sh := _near_terrain_shader()
		if _near_material.shader != near_sh:
			_near_material.shader = near_sh


func _on_settings_changed() -> void:
	var shader := _terrain_shader()
	if _material.shader != shader:
		_material.shader = shader
	var interior := _interior_terrain_shader()
	if _interior_material.shader != interior:
		_interior_material.shader = interior
	var close_sh := _close_terrain_shader()
	if _close_material.shader != close_sh:
		_close_material.shader = close_sh
	var near_sh := _near_terrain_shader()
	if _near_material.shader != near_sh:
		_near_material.shader = near_sh
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("aerial_detail", GraphicsQuality.level() == GraphicsQuality.HIGH)
	var split_factor := float(GraphicsQuality.value("tile_split"))
	for i in mini(_tiles.size(), _tile_entries.size()):
		var e: Dictionary = _tile_entries[i]
		var node := _tiles[i]
		var morph_vec := _tile_morph_for(int(e["level"]), split_factor, int(e.get("finer_mask", 0)))
		var nid := node.get_instance_id()
		if _node_morph.get(nid) != morph_vec:
			_node_morph[nid] = morph_vec
			node.set_instance_shader_parameter("tile_morph", morph_vec)
	_apply_globe_ground()


func _apply_globe_ground() -> void:
	var on := _ground_bound and GraphicsQuality.level() != GraphicsQuality.LOW
	main.globe._set_surface("ground_on", 1.0 if on else 0.0)


func set_farm_layout(tex: Texture2D) -> void:
	var tid: int = tex.get_instance_id() if tex != null else 0
	for m: ShaderMaterial in [_material, _interior_material, _close_material, _near_material]:
		var mid: int = m.get_instance_id()
		if _farm_layout_bound.get(mid, -1) != tid:
			_farm_layout_bound[mid] = tid
			m.set_shader_parameter("farm_layout", tex)
	# Trees read the same layout, so none stand in a painted field.
	for m in SceneryAssets.all_materials():
		var mat: ShaderMaterial = m
		var mid: int = mat.get_instance_id()
		if _farm_layout_bound.get(mid, -1) != tid:
			_farm_layout_bound[mid] = tid
			mat.set_shader_parameter("farm_layout", tex)


func set_people_look(tex: Texture2D) -> void:
	var tid: int = tex.get_instance_id() if tex != null else 0
	for m: ShaderMaterial in [_material, _interior_material, _close_material, _near_material]:
		var mid: int = m.get_instance_id()
		if _people_look_bound.get(mid, -1) != tid:
			_people_look_bound[mid] = tid
			m.set_shader_parameter("people_look", tex)
			m.set_shader_parameter("people_on", 1.0)


func set_tree_density(density: PackedFloat32Array) -> void:
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("tree_density", density)


func set_scenery_handoffs(forest_km: Vector2, boulder_km: Vector2) -> void:
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("forest_handoff_km", forest_km)
		m.set_shader_parameter("boulder_handoff_km", boulder_km)


func set_society_season(season: float, year: int) -> void:
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("society_season", season)
		m.set_shader_parameter("rotation_year", float(year % 4))


func set_river_mask(mask: RiverMask) -> void:
	# A GPU window recenter keeps its serial. A changed course is drawn into the tiles it runs
	# through (_stale), while the rest of the land stands.
	if mask.serial != _course_serial:
		_course_serial = mask.serial
		var chart: Image = (mask.chart if mask.chart != null else main.sim.basin_map()) if mask.has_global else null
		main.globe._set_surface("basins_on", chart != null)
		if chart != null:
			main.globe._set_surface("basins", ImageTexture.create_from_image(chart))
	mask.upload_to(_material)
	mask.upload_to(_interior_material)
	mask.upload_to(_close_material)
	mask.upload_to(_near_material)


func set_approach(path: PackedVector3Array, deck := Vector4.ZERO, deck_at := Vector3.ZERO) -> void:
	var count := path.size()
	path.resize(16)
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("approach", path)
		m.set_shader_parameter("approach_count", count)
		m.set_shader_parameter("bridge_deck", deck)
		m.set_shader_parameter("bridge_start", deck_at)


func set_river_state(state: ImageTexture) -> void:
	if is_same(state, _river_state_bound):
		return
	_river_state_bound = state
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("river_reach_data", state)


func set_river_flow_time(time: float) -> void:
	for m in [_material, _interior_material, _close_material, _near_material]:
		m.set_shader_parameter("river_flow_time", time)


static func tile_key(face: int, level: int, tx: int, ty: int) -> int:
	# Same 64-bit address as TerrainTileKey.pack(), including sub-kilometre tiles.
	return (face << 40) | (level << 32) | (ty << 16) | tx


static func key_face(k: int) -> int:
	return (k >> 40) & 7


static func key_level(k: int) -> int:
	return (k >> 32) & 31


static func key_tx(k: int) -> int:
	return k & 65535


static func key_ty(k: int) -> int:
	return (k >> 16) & 65535


static func parent_key(k: int) -> int:
	var f := key_face(k)
	var l := key_level(k) - 1
	var tx := key_tx(k) >> 1
	var ty := key_ty(k) >> 1
	return tile_key(f, l, tx, ty)


static func _cube_tile_center_dir(face: int, level: int, tx: int, ty: int) -> Vector3:
	var n := float(1 << level)
	var u := -1.0 + (float(tx) + 0.5) * (2.0 / n)
	var v := -1.0 + (float(ty) + 0.5) * (2.0 / n)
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


# Part 1 streams the same terrain over the whole planet, once its water has been surveyed.
func shaping() -> bool:
	return not bool(main.state.get("locked", false))


func streams() -> bool:
	return not shaping() or bool(main.state.get("shaping", {}).get("water_ready", false))


func sync_planet(state: Dictionary) -> void:
	if not streams() or state.get("busy", false):
		return
	var want_side := int(GraphicsQuality.value("tile_side"))
	var gg := int(state.get("grid_generation", -1))
	if gg != _grid_generation or want_side != _tile_side_cur or _streamed_shaping != 1:
		_invalidate_all()
		_streamed_shaping = 1
		_grid_generation = gg
		_land_serial = -1
		_tile_side_cur = want_side
		side = want_side
		main.globe.set_open_world(true)
	if not _initialized:
		_initialized = true
		_sync_view()


# Initializes/refreshes quadtree streaming state for Part 2. A new planet or preset detail
# invalidates all cached tiles. Where an act or time changes the land, only those tiles are
# drawn again, and each stays on screen until its new shape is ready (_stale).
func build(state: Dictionary) -> bool:
	var sp: Dictionary = state.get("species", {})
	if not sp.get("present", false):
		return false
	center = sp["direction"]
	radius_km = maxf(350.0, float(sp.get("region_km", 350.0)))
	if not bool(state.get("locked", false)):
		return false
	var want_side := int(GraphicsQuality.value("tile_side"))
	var gg := int(state.get("grid_generation", -1))
	var ls := int(state.get("society", {}).get("land_serial", 0))
	if gg != _grid_generation or want_side != _tile_side_cur or _streamed_shaping != 0:
		_invalidate_all()
		_streamed_shaping = 0
		main.globe.set_open_world(false)
		_grid_generation = gg
		_tile_side_cur = want_side
		side = want_side
	_land_serial = ls
	if not _initialized:
		ensure_ready_sync()
	return true


func ensure_ready_sync() -> void:
	if main == null or not bool(main.state.get("locked", false)) or _tile_side_cur <= 0:
		return
	# High over the planet the globe itself is what shows: the tiles come as the camera does.
	if not (main.journey.playing and main.rig.dist > 0.7):
		_update_streaming(true)
	_initialized = true
	_sync_view()


func is_settled() -> bool:
	return _tiles_in == (1.0 if _terrain_vis else 0.0) and not _waiting and _in_flight.is_empty() and _completed.is_empty() and _refresh.is_empty() and _refreshed.is_empty() \
		and (shaping() or not _terrain_vis or _ground_seen == _ground_now())


# What the ground under the tiles depends on: the land the player or time changed, and the rivers' courses.
func _ground_now() -> Array:
	return [int(main.state.get("version", -1)) if shaping() else _land_serial, _course_serial]


func pop_upgraded_l6() -> Array:
	if _upgraded_l6.is_empty():
		return []
	var out := _upgraded_l6.duplicate()
	_upgraded_l6.clear()
	return out


func _indices_for(stitch_mask: int) -> PackedInt32Array:
	if not _tile_indices.has(stitch_mask):
		_tile_indices[stitch_mask] = main.sim.get_terrain_tile_indices(_tile_side_cur, stitch_mask)
	return _tile_indices[stitch_mask]


func _release_active_nodes() -> void:
	for tile in _active_nodes.values():
		var node: MeshInstance3D = tile
		node.hide()
		_free_nodes.append(node)
	_active_nodes.clear()
	_tiles.clear()
	_tile_entries.clear()
	_l6_active.clear()
	mesh_vertex_count = 0


func _invalidate_all() -> void:
	_generation += 1
	_wait_all_tasks()
	_completed.clear()
	_cache.clear()
	_revisions.clear()
	_revisions_for = []
	_ground_seen = []
	_refresh.clear()
	_refreshed.clear()
	_waiting = false
	_ground_keys.clear()
	_ground_leaves.clear()
	_tile_indices.clear()
	_release_active_nodes()
	_drawn_signature = ""
	_initialized = false
	_upgraded_l6.clear()
	if main != null and main.sim != null:
		main.sim.clear_terrain_tiles()
	if _cover_img != null:
		_cover_img.fill(Color(0, 0, 0, 1))
		if main != null and main.globe != null:
			main.globe.set_tile_cover(_cover_img, false)


func _wait_all_tasks() -> void:
	for job in _in_flight.values():
		var tid := int(job["task_id"])
		if tid >= 0:
			WorkerThreadPool.wait_for_task_completion(tid)
	_in_flight.clear()


func _poll_tasks(wait_all := false) -> void:
	var done_keys: Array[int] = []
	for k in _in_flight.keys():
		var job: Dictionary = _in_flight[k]
		var tid := int(job["task_id"])
		if wait_all:
			WorkerThreadPool.wait_for_task_completion(tid)
			done_keys.append(int(k))
		elif WorkerThreadPool.is_task_completed(tid):
			WorkerThreadPool.wait_for_task_completion(tid)
			done_keys.append(int(k))
	for k in done_keys:
		var job: Dictionary = _in_flight[k]
		_in_flight.erase(k)
		_completed.append(job)


func _pending_install(key: int) -> bool:
	for job in _completed:
		if job.key == key:
			return true
	return false


func _install_completed(budget: int) -> void:
	var installed := 0
	while not _completed.is_empty() and installed < budget:
		var job: Dictionary = _completed.pop_front()
		if int(job["gen"]) != _generation or int(job["side"]) != _tile_side_cur:
			continue
		var box: Array = job.get("result_box", [])
		var res: Dictionary = box[0] if not box.is_empty() else {}
		if res.is_empty():
			_refresh.erase(int(job["key"]))
			continue
		var entry := _make_cache_entry(job, res)
		if job.get("again", false):
			_refresh.erase(int(job["key"]))
			_refreshed.append(entry)
			tiles_installed += 1
			continue
		_cache[int(job["key"])] = entry
		installed += 1
		tiles_installed += 1
	if _refresh.is_empty() and not _refreshed.is_empty():
		for entry in _refreshed:
			_cache[int(entry["key"])] = entry
		_refreshed.clear()


# Whether a drawn tile shows ground that has changed since it was built.
func _stale(entry: Dictionary) -> bool:
	return int(_revisions.get(int(entry["key"]), 0)) > int(entry["revision"])


func _read_revisions(keys: PackedInt64Array) -> void:
	_ground_seen = _ground_now()
	var now := [_ground_seen, hash(keys)]
	if now == _revisions_for:
		return
	_revisions_for = now
	var counts: PackedInt32Array = main.sim.tile_revisions(keys)
	_revisions.clear()
	for i in keys.size():
		_revisions[keys[i]] = counts[i]


func _make_cache_entry(job: Dictionary, res: Dictionary) -> Dictionary:
	var arrays: Array = res.get("arrays", [])
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX] if arrays.size() == Mesh.ARRAY_MAX and arrays[Mesh.ARRAY_VERTEX] != null else PackedVector3Array()
	var f := int(job["face"])
	var l := int(job["level"])
	var tx := int(job["tx"])
	var ty := int(job["ty"])
	return {
		"key": int(job["key"]),
		"face": f,
		"level": l,
		"tx": tx,
		"ty": ty,
		"cdir": _cube_tile_center_dir(f, l, tx, ty),
		"tile_rad": 1.6 / float(1 << l),
		"known_state": int(job["known_state"]),
		"side": int(job["side"]),
		"arrays": arrays,
		"anchor": res.get("anchor", Vector3.ZERO),  # the vertices are stored relative to it
		"has_known": bool(res.get("has_known", false)) and not verts.is_empty(),
		"all_interior": bool(res.get("all_interior", false)),
		"vcount": verts.size(),
		"meshes": {},
		"last_used": _frame_tick,
		"revision": int(res.get("revision", 0)),
	}


func _tile_mesh(entry: Dictionary, stitch_mask: int) -> ArrayMesh:
	var meshes: Dictionary = entry["meshes"]
	if meshes.has(stitch_mask):
		return meshes[stitch_mask]
	var mesh := _laid_out(entry["arrays"], _indices_for(stitch_mask))
	meshes[stitch_mask] = mesh
	return mesh


static func _laid_out(src: Array, indices: PackedInt32Array) -> ArrayMesh:
	var data := []
	data.resize(Mesh.ARRAY_MAX)
	data[Mesh.ARRAY_VERTEX] = src[Mesh.ARRAY_VERTEX]
	data[Mesh.ARRAY_NORMAL] = src[Mesh.ARRAY_NORMAL]
	data[Mesh.ARRAY_CUSTOM0] = src[Mesh.ARRAY_CUSTOM0]
	data[Mesh.ARRAY_CUSTOM1] = src[Mesh.ARRAY_CUSTOM1]
	data[Mesh.ARRAY_CUSTOM2] = src[Mesh.ARRAY_CUSTOM2]
	data[Mesh.ARRAY_COLOR] = src[Mesh.ARRAY_COLOR]
	# The ground's metres on its cube face, for the close surface detail (surface_detail.gdshaderinc).
	data[Mesh.ARRAY_TEX_UV] = src[Mesh.ARRAY_TEX_UV]
	data[Mesh.ARRAY_INDEX] = indices
	var flags := (Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT) | \
		(Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM1_SHIFT) | \
		(Mesh.ARRAY_CUSTOM_RG_HALF << Mesh.ARRAY_FORMAT_CUSTOM2_SHIFT)
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, data, [], {}, flags)
	return mesh


# Whether cached tiles, at most `deep` levels finer, cover this one; if so, `out` gets them.
func _covered_by_finer(face: int, level: int, tx: int, ty: int, deep: int, out: Dictionary) -> bool:
	var found := {}
	for i in 4:
		var x := tx * 2 + (i & 1)
		var y := ty * 2 + (i >> 1)
		var k := tile_key(face, level + 1, x, y)
		if _cache.has(k):
			_cache[k]["last_used"] = _frame_tick
			found[k] = true
		elif main.sim.tile_terrain_state(face, level + 1, x, y) != 0 \
				and (deep <= 1 or not _covered_by_finer(face, level + 1, x, y, deep - 1, found)):
			return false
	if found.is_empty():
		return false
	out.merge(found)
	return true


func _collect_cached_descendants(face: int, level: int, tx: int, ty: int, out: Dictionary) -> void:
	var cl := level + 1
	for cy in 2:
		for cx in 2:
			var ctx := tx * 2 + cx
			var cty := ty * 2 + cy
			if main.sim.tile_terrain_state(face, cl, ctx, cty) == 0:
				continue
			var ck := tile_key(face, cl, ctx, cty)
			if _cache.has(ck):
				_cache[ck]["last_used"] = _frame_tick
				out[ck] = true
			elif cl < 6:
				_collect_cached_descendants(face, cl, ctx, cty, out)


var _stream_cam_pos := Vector3.ZERO
var _stream_target := Vector3.ZERO
var _stream_dist := -1.0
var _stream_frustum := []
var _stream_split := 0.0
var _stream_ms := 0


func _update_streaming(sync_all: bool) -> void:
	if main == null or not streams() or _streamed_shaping != int(shaping()) or _tile_side_cur <= 0:
		return
	if not _terrain_vis and (sync_all or (ahead.is_empty() and _in_flight.is_empty() and _completed.is_empty())):
		return
	_frame_tick += 1

	var had_work := not _in_flight.is_empty() or not _completed.is_empty()
	_poll_tasks(sync_all)
	var installed_before := tiles_installed
	_install_completed(100000 if sync_all else (MAX_INSTALLS_PER_FRAME if ahead.is_empty() else AHEAD_INSTALLS))
	if not _terrain_vis:
		_build_ahead()
		return

	var rig: CameraRig = main.rig
	var cam: Camera3D = rig.camera if rig != null else null
	var cam_pos := rig.eye() if cam != null and cam.is_inside_tree() else rig.target * (1.0 + rig.dist)
	var frustum := rig.frustum() if cam != null and cam.is_inside_tree() else []
	var split_factor := float(GraphicsQuality.value("tile_split"))
	var ground_same := _ground_seen == _ground_now()
	# A still view with nothing on its way draws what it drew: the same eye, aim, lens and detail.
	if not sync_all and not had_work and tiles_installed == installed_before and not _waiting \
			and _refresh.is_empty() and _refreshed.is_empty() and ahead.is_empty() \
			and _streamed_shaping == 0 and _drawn_signature != "" and ground_same \
			and cam_pos.distance_squared_to(_stream_cam_pos) < 1e-12 \
			and rig.target.distance_squared_to(_stream_target) < 1e-12 \
			and absf(rig.dist - _stream_dist) < 1e-7 and frustum == _stream_frustum and split_factor == _stream_split:
		return
	var now_ms := Time.get_ticks_msec()
	var workers_full := _in_flight.size() >= MAX_IN_FLIGHT - _completed.size()
	var move_lim := maxf(rig.dist * 0.025, 0.00015)
	if not sync_all and tiles_installed == installed_before and (not _waiting or workers_full) \
			and _refresh.is_empty() and _refreshed.is_empty() and ahead.is_empty() \
			and _drawn_signature != "" and ground_same and split_factor == _stream_split \
			and now_ms - _stream_ms < 33 \
			and cam_pos.distance_to(_stream_cam_pos) < move_lim \
			and absf(rig.dist - _stream_dist) < move_lim:
		return
	_stream_ms = now_ms
	_stream_frustum = frustum.duplicate()
	_stream_split = split_factor
	_stream_cam_pos = cam_pos
	_stream_target = rig.target
	_stream_dist = rig.dist
	var use_frustum := frustum.size() == 6 and not sync_all
	var disp_margin := Globe.EXAGGERATION * 0.002 + 0.02
	var sel: Dictionary = main.sim.select_terrain_tiles(cam_pos, rig.dist, frustum, use_frustum, split_factor, disp_margin)

	var faces: PackedInt32Array = sel.get("faces", PackedInt32Array())
	var levels: PackedInt32Array = sel.get("levels", PackedInt32Array())
	var txs: PackedInt32Array = sel.get("txs", PackedInt32Array())
	var tys: PackedInt32Array = sel.get("tys", PackedInt32Array())
	var states: PackedByteArray = sel.get("known_states", PackedByteArray())
	var sel_count := faces.size()

	var missing: Array = []
	var sync_jobs: Array = []
	for i in sel_count:
		var f := faces[i]
		var l := levels[i]
		var tx := txs[i]
		var ty := tys[i]
		var ks := states[i]
		var k := tile_key(f, l, tx, ty)
		if _cache.has(k):
			_cache[k]["last_used"] = _frame_tick
			continue
		if sync_all:
			sync_jobs.append({"key": k, "face": f, "level": l, "tx": tx, "ty": ty, "known_state": ks, "side": _tile_side_cur, "result_box": [{}]})
		elif not _in_flight.has(k):
			var cdir := _cube_tile_center_dir(f, l, tx, ty)
			missing.append({"key": k, "face": f, "level": l, "tx": tx, "ty": ty, "known_state": ks, "d2": cam_pos.distance_squared_to(cdir)})
	if sync_all and not sync_jobs.is_empty():
		_build_tiles_sync(sync_jobs)

	# Until a tile is built, the finer ones inside it stand in for it if they cover it (the camera climbs: they were
	# on screen a moment ago). Otherwise its nearest cached ancestor does, and holds back everything else inside it.
	var forced_parents := {}
	var initial_keys := {}
	for i in sel_count:
		var f := faces[i]
		var l := levels[i]
		var tx := txs[i]
		var ty := tys[i]
		var k := tile_key(f, l, tx, ty)
		if _cache.has(k):
			initial_keys[k] = true
		elif _covered_by_finer(f, l, tx, ty, FINER_LEVELS, initial_keys):
			pass
		else:
			var cur_l := l - 1
			var cur_tx := tx >> 1
			var cur_ty := ty >> 1
			var found_anc := false
			while cur_l >= 3:
				var anc := tile_key(f, cur_l, cur_tx, cur_ty)
				if _cache.has(anc):
					forced_parents[anc] = true
					_cache[anc]["last_used"] = _frame_tick
					found_anc = true
					break
				cur_l -= 1
				cur_tx >>= 1
				cur_ty >>= 1
			if not found_anc and l < 6:
				_collect_cached_descendants(f, l, tx, ty, initial_keys)

	var drawn_keys := {}
	for k in initial_keys.keys():
		var blocked := false
		var cur_l := key_level(k) - 1
		var cur_f := key_face(k)
		var cur_tx := key_tx(k) >> 1
		var cur_ty := key_ty(k) >> 1
		while cur_l >= 3:
			if forced_parents.has(tile_key(cur_f, cur_l, cur_tx, cur_ty)):
				blocked = true
				break
			cur_l -= 1
			cur_tx >>= 1
			cur_ty >>= 1
		if not blocked:
			drawn_keys[k] = true

	for anc in forced_parents.keys():
		var blocked := false
		var cur_l := key_level(anc) - 1
		var cur_f := key_face(anc)
		var cur_tx := key_tx(anc) >> 1
		var cur_ty := key_ty(anc) >> 1
		while cur_l >= 3:
			if forced_parents.has(tile_key(cur_f, cur_l, cur_tx, cur_ty)):
				blocked = true
				break
			cur_l -= 1
			cur_tx >>= 1
			cur_ty >>= 1
		if not blocked:
			drawn_keys[anc] = true

	if rig.dist < 0.065:
		var cut: Array = main.sim.surface_cut(PackedInt64Array(drawn_keys.keys()), PackedInt64Array(_cache.keys()), rig.target, rig.dist)
		var wanted: PackedInt64Array = cut[1]
		var cut_jobs: Array = []
		for k in wanted:
			if _cache.has(k):
				_cache[k]["last_used"] = _frame_tick
			elif not _in_flight.has(k):
				var l := key_level(k)
				var f := key_face(k)
				var tx := key_tx(k)
				var ty := key_ty(k)
				var job := {"key": k, "face": f, "level": l, "tx": tx, "ty": ty, "known_state": 2, "side": _tile_side_cur}
				if sync_all:
					job["result_box"] = [{}]
					cut_jobs.append(job)
				else:
					# Finish shallow sibling sets first. Keep room for new base tiles.
					job.d2 = 0.00025 * (l - 6) + rig.target.distance_squared_to(_cube_tile_center_dir(f, l, tx, ty))
					missing.append(job)
		if sync_all and not cut_jobs.is_empty():
			_build_tiles_sync(cut_jobs)
		if sync_all and not wanted.is_empty():
			cut = main.sim.surface_cut(PackedInt64Array(drawn_keys.keys()), PackedInt64Array(_cache.keys()), rig.target, rig.dist)
		drawn_keys.clear()
		for k in cut[0]:
			drawn_keys[k] = true

	_read_revisions(PackedInt64Array(drawn_keys.keys()))
	if missing.is_empty() and _refresh.is_empty() and _refreshed.is_empty():
		for k in drawn_keys:
			if _stale(_cache[k]):
				_refresh[k] = true
	for k in _refresh:
		if _in_flight.has(k) or _pending_install(k) or not _cache.has(k):
			continue
		var e: Dictionary = _cache[k]
		missing.append({"key": k, "face": e["face"], "level": e["level"], "tx": e["tx"], "ty": e["ty"],
			"known_state": e["known_state"], "again": true, "d2": cam_pos.distance_squared_to(e["cdir"])})

	_waiting = not missing.is_empty()
	# Reserve completed jobs' slots and keys until publication instead of building them again.
	var capacity := (MAX_IN_FLIGHT if ahead.is_empty() else AHEAD_IN_FLIGHT) - _completed.size()
	if not sync_all and not missing.is_empty() and _in_flight.size() < capacity:
		missing.sort_custom(func(a, b): return float(a["d2"]) < float(b["d2"]))
		for m in missing:
			if _in_flight.size() >= capacity:
				break
			_start_tile(m)
	if not sync_all:
		_build_ahead()

	var draw_list: Array[Dictionary] = []
	var key_list := drawn_keys.keys()
	key_list.sort()
	var sig_parts := PackedStringArray()
	for k in key_list:
		var entry: Dictionary = _cache[k]
		if bool(entry["has_known"]):
			draw_list.append(entry)
			sig_parts.append("%d.%d" % [k, entry["revision"]])
	var sig := "|".join(sig_parts)

	if sig != _drawn_signature:
		_apply_drawn_list(draw_list, sig)

	_evict_lru(drawn_keys)


func _build_tiles_sync(jobs: Array) -> void:
	if jobs.is_empty():
		return
	var sim_ref: SimCore = main.sim
	var build_side := _tile_side_cur
	if jobs.size() == 1:
		var j: Dictionary = jobs[0]
		var res: Dictionary = sim_ref.build_terrain_tile_arrays(
			int(j["face"]), int(j["level"]), int(j["tx"]), int(j["ty"]), build_side, EXAGGERATION)
		_cache[int(j["key"])] = _make_cache_entry(j, res)
		tile_builds += 1
		tiles_installed += 1
		return
	var gid := WorkerThreadPool.add_group_task(func(idx: int) -> void:
		var j: Dictionary = jobs[idx]
		(j["result_box"] as Array)[0] = sim_ref.build_terrain_tile_arrays(
			int(j["face"]), int(j["level"]), int(j["tx"]), int(j["ty"]), build_side, EXAGGERATION)
	, jobs.size(), -1, true, "sync terrain tiles")
	WorkerThreadPool.wait_for_group_task_completion(gid)
	for j in jobs:
		var res: Dictionary = (j["result_box"] as Array)[0]
		_cache[int(j["key"])] = _make_cache_entry(j, res)
		tile_builds += 1
		tiles_installed += 1


func _start_tile(m: Dictionary) -> void:
	var k := int(m["key"])
	if _pending_install(k):
		return
	var f := int(m["face"])
	var l := int(m["level"])
	var tx := int(m["tx"])
	var ty := int(m["ty"])
	var result_box := [{}]
	var job := {
		"key": k, "face": f, "level": l, "tx": tx, "ty": ty,
		"known_state": int(m["known_state"]), "side": _tile_side_cur, "gen": _generation,
		"result_box": result_box, "task_id": -1, "again": m.get("again", false),
	}
	var sim_ref: SimCore = main.sim
	var build_side := _tile_side_cur
	job["task_id"] = WorkerThreadPool.add_task(func():
		result_box[0] = sim_ref.build_terrain_tile_arrays(f, l, tx, ty, build_side, EXAGGERATION)
	, true)
	_in_flight[k] = job
	tile_builds += 1


# The tiles the coming views need, built with what the present one leaves free. The widest come
# first: a tile is only drawn whole, and until it is there its parent stands in for it.
func _build_ahead() -> void:
	if ahead.is_empty():
		_coming.clear()
		return
	if _frame_tick % 5 == 0:
		_coming.clear()
		var listed := {}
		for i in ahead.size():
			var v: Dictionary = ahead[i]
			var sel: Dictionary = main.sim.select_terrain_tiles(v["eye"], v["dist"], v["planes"], true,
				float(GraphicsQuality.value("tile_split")), Globe.EXAGGERATION * 0.002 + 0.02)
			var faces: PackedInt32Array = sel.get("faces", PackedInt32Array())
			var levels: PackedInt32Array = sel.get("levels", PackedInt32Array())
			var txs: PackedInt32Array = sel.get("txs", PackedInt32Array())
			var tys: PackedInt32Array = sel.get("tys", PackedInt32Array())
			var states: PackedByteArray = sel.get("known_states", PackedByteArray())
			var keys := PackedInt64Array()
			for j in faces.size():
				var k := tile_key(faces[j], levels[j], txs[j], tys[j])
				keys.append(k)
				_foresee(k, int(states[j]), i, listed)
			if float(v["dist"]) < 0.065:
				var cut: Array = main.sim.surface_cut(keys, PackedInt64Array(_cache.keys()), v["target"], v["dist"])
				for k: int in cut[1]:
					_foresee(k, 2, i, listed)
		_coming.sort_custom(func(a, b): return a["first"] < b["first"])
	while not _coming.is_empty() and _in_flight.size() + _completed.size() < AHEAD_IN_FLIGHT:
		var m: Dictionary = _coming.pop_front()
		if not _in_flight.has(m["key"]) and not _cache.has(m["key"]):
			_start_tile(m)


func _foresee(k: int, known_state: int, view: int, listed: Dictionary) -> void:
	if _cache.has(k):
		_cache[k]["last_used"] = _frame_tick
	elif not _in_flight.has(k) and not listed.has(k):
		listed[k] = true
		_coming.append({"key": k, "face": key_face(k), "level": key_level(k), "tx": key_tx(k), "ty": key_ty(k),
			"known_state": known_state, "first": view * 16 + key_level(k)})


func _apply_drawn_list(draw_list: Array[Dictionary], sig: String) -> void:
	_drawn_signature = sig
	var c_faces := PackedInt32Array()
	var c_levels := PackedInt32Array()
	var c_txs := PackedInt32Array()
	var c_tys := PackedInt32Array()
	var c_revs := PackedInt64Array()
	var n := draw_list.size()
	c_faces.resize(n)
	c_levels.resize(n)
	c_txs.resize(n)
	c_tys.resize(n)
	c_revs.resize(n)
	for i in n:
		var e: Dictionary = draw_list[i]
		c_faces[i] = int(e["face"])
		c_levels[i] = int(e["level"])
		c_txs[i] = int(e["tx"])
		c_tys[i] = int(e["ty"])
		c_revs[i] = int(e["revision"])

	var commit: Dictionary = main.sim.commit_terrain_tiles(c_faces, c_levels, c_txs, c_tys, c_revs)
	var stitches: PackedByteArray = commit.get("stitch_masks", PackedByteArray())
	var finer_masks: PackedByteArray = commit.get("finer_masks", PackedByteArray())
	var cover_bytes: PackedByteArray = commit.get("tile_cover", PackedByteArray())
	terrain_revision = int(commit.get("revision", terrain_revision))
	var split_factor := float(GraphicsQuality.value("tile_split"))

	var next_nodes := {}
	var next_tiles: Array[MeshInstance3D] = []
	var next_entries: Array[Dictionary] = []
	var prev_l6 := _l6_active
	_ground_keys.clear()
	_ground_leaves.clear()
	var next_l6 := {}
	var vsum := 0

	var reuse_keys := {}
	for e in draw_list:
		reuse_keys[int(e["key"])] = true
	for k in _active_nodes.keys():
		if not reuse_keys.has(k):
			var old: MeshInstance3D = _active_nodes[k]
			old.hide()
			_free_nodes.append(old)

	var part2_no_cut: bool = main != null and main.globe != null and (main.globe._known_key != 0 or _streamed_shaping == 1)
	var rig: CameraRig = main.rig if main != null else null
	var cam_pos: Vector3 = rig.eye() if rig != null else Vector3(0.0, 2.0, 0.0)
	var pkm: float = float(main.state.get("params", {}).get("radius_km", 6371.0)) if main != null else 6371.0
	var close_lim := 820.0 / maxf(pkm, 1.0)
	var near_lim := 15.0 / maxf(pkm, 1.0)
	_mat_cam_pos = cam_pos
	for i in n:
		var e: Dictionary = draw_list[i]
		var k := int(e["key"])
		var smask := int(stitches[i]) if i < stitches.size() else 0
		var fmask := int(finer_masks[i]) if i < finer_masks.size() else 0
		var node: MeshInstance3D = _active_nodes[k] if _active_nodes.has(k) else null
		var is_new := node == null
		if is_new:
			if not _free_nodes.is_empty():
				node = _free_nodes.pop_back()
			else:
				node = MeshInstance3D.new()
				_terrain.add_child(node)
		var mesh := _tile_mesh(e, smask)
		var interior_ok: bool = _tiles_in >= 1.0 and (part2_no_cut or bool(e["all_interior"]))
		var cd := cam_pos.distance_to(e["cdir"] as Vector3)
		var trad := float(e["tile_rad"])
		var want_mat: ShaderMaterial = _material
		if interior_ok:
			if cd - trad < near_lim:
				want_mat = _near_material
			elif cd + trad < close_lim:
				want_mat = _close_material
			else:
				want_mat = _interior_material
		if is_new or node.mesh != mesh:
			node.mesh = mesh
			# The node holds the anchor and the mesh the small offsets from it: Godot's float32 sums the
			# anchor and the floating origin exactly when they lie close, so the ground keeps its millimetres.
			var anchor: Vector3 = e["anchor"]
			node.position = anchor
			node.set_instance_shader_parameter("tile_face", int(e["face"]))
			node.set_instance_shader_parameter("tile_anchor", anchor)
			var box := mesh.get_aabb()
			box.position += anchor
			var near := Vector3.ZERO.clamp(box.position, box.end).length()
			var far := box.position.abs().max(box.end.abs()).length()
			node.extra_cull_margin = maxf(absf(near - 1.0), absf(far - 1.0)) * (Globe.EXAGGERATION / EXAGGERATION - 1.0)
		e["finer_mask"] = fmask
		var morph_vec := _tile_morph_for(int(e["level"]), split_factor, fmask)
		var nid := node.get_instance_id()
		if _node_morph.get(nid) != morph_vec:
			_node_morph[nid] = morph_vec
			node.set_instance_shader_parameter("tile_morph", morph_vec)
		if node.material_override != want_mat:
			node.material_override = want_mat
		if not node.visible:
			node.visible = true
		next_nodes[k] = node
		next_tiles.append(node)
		next_entries.append(e)
		vsum += int(e["vcount"])
		if int(e["level"]) >= 6:
			var part := k
			var stamp := hash([k, smask, e["revision"]])
			_ground_leaves[k] = stamp
			while key_level(part) >= 6:
				_ground_keys[part] = int(_ground_keys.get(part, 0)) ^ stamp
				part = parent_key(part)
			var shift := int(e["level"]) - 6
			var root := Vector3i(int(e["face"]), int(e["tx"]) >> shift, int(e["ty"]) >> shift)
			next_l6[root] = smask
	for root: Vector3i in next_l6:
		next_l6[root] = _ground_keys[tile_key(root.x, 6, root.y, root.z)]
		if prev_l6.get(root, -1) != next_l6[root]:
			_upgraded_l6.append(root)

	_active_nodes = next_nodes
	_tiles = next_tiles
	_tile_entries = next_entries
	_l6_active = next_l6
	mesh_vertex_count = vsum
	_update_tile_shadows(true)
	_built_for = "quadtree:n=%d|side=%d|rev=%d" % [n, _tile_side_cur, terrain_revision]

	if cover_bytes.size() == COVER_W * COVER_H and _cover_img != null:
		_cover_img.set_data(COVER_W, COVER_H, false, Image.FORMAT_R8, cover_bytes)
		main.globe.set_tile_cover(_cover_img, _terrain_vis and _tiles_in >= 1.0)


func ground_stamp(face: int, level: int, x: int, y: int) -> int:
	var k := tile_key(face, level, x, y)
	while key_level(k) >= 6:
		if _ground_leaves.has(k):
			return _ground_leaves[k]
		k = parent_key(k)
	# If terrain has already refined finer than `level` under this L6 cell, treat it as resident (0)
	# instead of re-hashing the whole subtree whenever an unrelated descendant splits or merges.
	if level > 6:
		var shift := level - 6
		if _l6_active.has(Vector3i(face, x >> shift, y >> shift)):
			return 0
	return -1


func _evict_lru(drawn_keys: Dictionary) -> void:
	var cap := int(GraphicsQuality.value("tile_cache")) + 512  # fine leaves and the ancestors needed while zooming back out
	if _cache.size() <= cap:
		return
	var victims: Array = []
	for k in _cache.keys():
		if drawn_keys.has(k):
			continue
		var e: Dictionary = _cache[k]
		var lvl := int(e["level"])
		if int(e["last_used"]) == _frame_tick:
			continue
		var score := int(e["last_used"]) + maxi(0, 6 - lvl) * 600
		victims.append([score, int(k)])
	victims.sort_custom(func(a, b): return a[0] < b[0])
	var to_drop := _cache.size() - cap
	for i in mini(to_drop, victims.size()):
		main.sim.discard_terrain_tile(int(victims[i][1]))
		_cache.erase(int(victims[i][1]))
		_refresh.erase(int(victims[i][1]))


# A new or loaded planet: cached tiles and active tasks belong to the planet before.
func forget() -> void:
	_invalidate_all()
	_course_serial = -1
	main.globe._set_surface("basins_on", false)
	GroundKind.forget()
	_ground_serial = GroundKind.serial
	_ground_version = -1
	_ground_bound = false
	_apply_globe_ground()
	_built_for = ""
	_grid_generation = -1
	_land_serial = -1
	_tile_side_cur = 0
	side = 0
	close = false
	_shown = false
	_terrain_vis = false
	_tiles_in = 0.0
	_initialized = false
	_terrain.hide()
	placed_exaggeration = Globe.EXAGGERATION
	_streamed_shaping = -1
	main.globe.set_open_world(false)
	terrain_revision = 0
	for tile in _free_nodes:
		tile.queue_free()
	_free_nodes.clear()
	_node_morph.clear()


func _exit_tree() -> void:
	if Game.settings_changed.is_connected(_on_settings_changed):
		Game.settings_changed.disconnect(_on_settings_changed)
	GroundKind.forget()
	_wait_all_tasks()


func _sync_ground() -> void:
	GroundKind.poll()
	if GroundKind.serial != _ground_serial and GroundKind.texture() != null:
		_ground_serial = GroundKind.serial
		main.globe._set_surface("data_ground", GroundKind.texture())
		_ground_bound = true
		_apply_globe_ground()
	if int(main.state.get("planet_serial", 0)) != main._planet_wanted:
		return
	var version: int = int(main.state.get("version", -1))
	if shaping():
		# The land changes all the time in Part 1: read its ground again when it has rested a little.
		var now_ms := Time.get_ticks_msec()
		if version != _ground_version and now_ms - _ground_asked_ms > 4000 and now_ms - main.last_edit_ms > 1200:
			if GroundKind.request(main.sim, main.state):
				_ground_version = version
				_ground_asked_ms = now_ms
	elif version != _ground_version:
		_ground_version = version if GroundKind.request(main.sim, main.state) else -1


func angle() -> float:
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	return radius_km / planet_km


static func frame_at(dir: Vector3) -> Array:
	var up := dir.normalized()
	var north := Vector3.UP - up * up.dot(Vector3.UP)
	if north.length() < 1e-5:
		north = Vector3.FORWARD
	north = north.normalized()
	var east := north.cross(up)
	return [up, north, east]


func _process(delta: float) -> void:
	if main != null and main.profiling:
		var t0 := Time.get_ticks_usec()
		_sync_ground()
		t0 = main._prof("region_ground", t0)
		_update_streaming(false)
		t0 = main._prof("region_stream", t0)
		_sync_view(delta)
		main._prof("region_sync_view", t0)
		return
	_sync_ground()
	_update_streaming(false)
	_sync_view(delta)


func shown() -> bool:
	return _shown


# Known-land fraction at `dir`: 1 on interior known ground, smoothly fading to 0 across the
# frontier rings, and strictly 0 on unknown land. Places, routes, voices and tools follow it;
# the terrain itself does not (terrain_at).
func detail_at(dir: Vector3) -> float:
	if not _shown or main == null or main.sim == null:
		return 0.0
	return float(main.sim.known_detail_at(dir))


# Whether streamed terrain covers `dir`: all land and a margin of sea, known or not.
func terrain_at(dir: Vector3) -> bool:
	if not _shown or main == null or main.sim == null:
		return false
	var fc := Globe._cube_face_uv(dir)
	var tx := clampi(int(floor((float(fc[1]) + 1.0) * 32.0)), 0, 63)
	var ty := clampi(int(floor((float(fc[2]) + 1.0) * 32.0)), 0, 63)
	return int(main.sim.tile_terrain_state(int(fc[0]), 6, tx, ty)) != 0


static func nearness(d: float) -> float:
	return 1.0 - smoothstep(CLOSE_IN, NEAR_TOP, d)


func sync_now() -> void:
	_sync_view()


func _update_tile_shadows(force: bool) -> void:
	if _tiles.is_empty():
		return
	var rig: CameraRig = main.rig if main != null else null
	var shadows_on := (rig.dist < NEAR_TOP) if rig != null else true
	if not shadows_on:
		if force or _tile_shadows:
			_tile_shadows = false
			for tile in _tiles:
				tile.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		return
	var cam_pos: Vector3 = rig.eye() if rig != null else Vector3(0.0, 2.0, 0.0)
	var altitude := maxf(cam_pos.length() - 1.0, 0.0015)
	var zoom_blend := clampf(smoothstep(0.06, 0.55, altitude), 0.0, 1.0)
	var land_f := 1.0 - smoothstep(0.10, 0.35, altitude)
	var sdist := lerpf(lerpf(0.35, 5.5, zoom_blend), clampf(rig.dist * 2.8, 0.00002, 0.35), land_f)
	if not force and _tile_shadows and absf(sdist - _shadow_dist_sent) <= sdist * 0.05 \
			and cam_pos.distance_to(_shadow_cam_pos) <= maxf(sdist * 0.08, 0.001):
		return
	_tile_shadows = true
	_shadow_cam_pos = cam_pos
	_shadow_dist_sent = sdist
	var lim_base := sdist * 1.25 + minf(0.03, sdist * 0.35)
	var n := mini(_tiles.size(), _tile_entries.size())
	for i in n:
		var e: Dictionary = _tile_entries[i]
		var in_range := cam_pos.distance_to(e["cdir"] as Vector3) <= lim_base + float(e["tile_rad"])
		_tiles[i].cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if in_range \
			else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


func _update_tile_materials() -> void:
	if _tiles.is_empty() or main == null or main.rig == null:
		return
	var cam_pos: Vector3 = main.rig.eye()
	var step_thr := 0.0004 if main.rig.dist < 0.02 else 0.003
	if cam_pos.distance_to(_mat_cam_pos) < step_thr:
		return
	_mat_cam_pos = cam_pos
	var part2_no_cut: bool = main.globe != null and (main.globe._known_key != 0 or _streamed_shaping == 1)
	var pkm: float = float(main.state.get("params", {}).get("radius_km", 6371.0))
	var close_lim := 820.0 / maxf(pkm, 1.0)
	var near_lim := 15.0 / maxf(pkm, 1.0)
	var n := mini(_tiles.size(), _tile_entries.size())
	for i in n:
		var e: Dictionary = _tile_entries[i]
		var interior_ok: bool = _tiles_in >= 1.0 and (part2_no_cut or bool(e["all_interior"]))
		var want_mat: ShaderMaterial = _material
		if interior_ok:
			var cd := cam_pos.distance_to(e["cdir"] as Vector3)
			var trad := float(e["tile_rad"])
			if cd - trad < near_lim:
				want_mat = _near_material
			elif cd + trad < close_lim:
				want_mat = _close_material
			else:
				want_mat = _interior_material
		if _tiles[i].material_override != want_mat:
			_tiles[i].material_override = want_mat


func _sync_view(delta := 0.0) -> void:
	var want: bool = streams() and _streamed_shaping == int(shaping()) and side > 0 and _initialized
	var rig: CameraRig = main.rig
	# In Part 1 the globe keeps the stage a little longer: its chart of craters and valleys is finer than the widest tiles.
	var from := TILES_TO_SHAPING if _streamed_shaping == 1 else TILES_TO
	var want_terrain: bool = want and (rig == null or rig.dist < (from + TILES_SLACK if _terrain_vis else from))
	if want != _shown:
		_shown = want
		main.globe.set_region(center, angle(), want, 0.0)
		_ring_sent = -1.0
	if want_terrain != _terrain_vis:
		_terrain_vis = want_terrain
		if want_terrain:
			_terrain.visible = true
		else:
			# Drain already-finished tasks without blocking on in-flight worker builds; remaining jobs
			# finish and cache cleanly in _update_streaming without stalling the zoom-out frame.
			_poll_tasks(false)
			_waiting = false
	_dissolve(delta)
	# In Part 1 nobody stands on the land: its natural detail shows (low), and nothing the people made (close).
	var kn := detail_at(rig.target) if rig != null and _streamed_shaping == 0 else 0.0
	var on_land := kn > (0.15 if close else 0.35)
	low = _shown and rig.dist < (CLOSE_OUT if low else CLOSE_IN)
	var want_close := _shown and on_land and rig.dist < (CLOSE_OUT if close else CLOSE_IN)
	if want_close != close:
		_set_close(want_close)
	var near := nearness(rig.dist) if _shown else 0.0
	_update_tile_shadows(false)
	_update_tile_materials()
	if _shown:
		var dim := near
		var ring := 1.0 - near
		if absf(dim - _dim_sent) > 0.004 or absf(ring - _ring_sent) > 0.004:
			_dim_sent = dim
			_ring_sent = ring
			main.globe.set_region_view(dim, ring)
	elif _dim_sent != 0.0:
		_dim_sent = 0.0
		main.globe.set_region_view(0.0, 0.0)
	var through := nearness(rig.dist)
	if absf(through - _near_sent) > 0.004:
		_near_sent = through
		main.globe.set_near(through)
	var f := frame_at(rig.target)
	main.land_sun = ((f[0] as Vector3) * 0.48 - (f[1] as Vector3) * 0.36 - (f[2] as Vector3) * 0.80).normalized()
	main.land_sun_amount = near
	var exag: float = main.globe.exaggeration_now
	if not close and _shown and not is_equal_approx(exag, placed_exaggeration) and absf(rig.dist - rig._target_dist) < rig.dist * 0.01 \
			and not rig.flying():
		placed_exaggeration = exag
		main.society_view.replace()


# The tiles come in over the globe's own surface, and go again, by a dissolve: the two differ too much to swap.
func _dissolve(delta: float) -> void:
	var step := minf(delta, 0.1) / TILES_IN_S
	var to := 1.0 if _terrain_vis else 0.0
	if _tiles_in == to or (_terrain_vis and _tiles.is_empty()):
		return
	var whole := _tiles_in >= 1.0
	_tiles_in = move_toward(_tiles_in, to, step)
	_material.set_shader_parameter("tiles_in", _tiles_in)
	if whole != (_tiles_in >= 1.0):
		_mat_cam_pos = Vector3.INF   # only _material can dissolve
		if _cover_img != null:
			main.globe.set_tile_cover(_cover_img, not whole)
	# Camera snaps can sync twice before the first positive delta. Zero at
	# the start of a fade-in must not hide the entire branch until orbit.
	if _tiles_in == 0.0 and not _terrain_vis:
		_terrain.visible = false
		_apply_drawn_list([], "")


func _set_close(on: bool) -> void:
	close = on
	placed_exaggeration = main.globe.exaggeration_now
	main.society_view.replace()
	main.society_view.apply_quality()
