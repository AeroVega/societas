# The forest's middle distance. Single trees stand to about 3 km from the camera (scenery_view.gd's
# fine tiles); a forest holds some 8,000 to the square kilometre, far too many to place one by one to
# the horizon, and the painted canopy (canopy.gdshaderinc) has no height, so the wood used to end in a
# step. Between the two stand groves: a hundred metres of forest in one instance, twenty trees of one
# card each, larger than life to close the canopy with fewer of them. They sink into the painted wood
# as they thin out.
#
# Decoration, like the rest of the scenery: the biome, the glades and the stands are those of the fine
# tiles, and fields, towns, roads and rivers keep their ground.
class_name GroveView
extends Node3D

const TILES := 4096                 # grove tiles across a cube face (2.4 km on Earth)
const LEVEL := 12                   # and the terrain level of that size
const STEPS := 24                   # groves across a tile (100 m on Earth)
const KINDS := 3                    # drawings of a biome's grove, each from another part of its mix of trees
const TREES := 20                   # trees a grove (a bit each beside the biome in a float: no more fit)
const FROM_KM := 2.9                # they rise as the fine trees' cards shrink away (FINE_PAINTED_SPECS)
const FROM_BLEND_KM := 0.35
const TO_KM := 10.0
const FADE_KM := 5.0
const SIZE := 2.35                  # a card's size against the tree it pictures (the fine cards stand at 1.8)
const GLASS_SIZE := 1.55            # and a glass tree's: the wood is open
const RIVER_KM := 0.020            # from the bank to a stem, before the shader moves it (up to 9 m)
const RESCAN_S := 0.35
const REBUILD_MS := 120             # new tiles are drawn at most this often
const TILES_PER_FRAME := 3
const MAX_TASKS := 4
const MAX_TILES := 220

var main: Node
var scenery: SceneryView
var instances := 0
var _tiles := {}                    # Vector3i(face, x, y) -> {"items", "bounds", "centre", "mask", "id"}
var _pending := {}
var _done := {}
var _lock := Mutex.new()
var _tasks: Array = []
var _wanted: Array = []
var _assign := {}
var _clearing := -1                 # the task that opens the groves to what was built, and what it does
var _clearing_job := {}
var _nodes := {}                    # "grove/<biome>/<kind>/<quarter>" -> MultiMeshInstance3D
var _material: ShaderMaterial
var _glass: ShaderMaterial          # the glass wood's
var _split := Vector3i(-1, 0, 0)
var _sig := ""
var _scan_ms := 0
var _rebuild_ms := 0
var _serial := 0
var _lot := 0                       # counts up with every clear: a tile asked for before it is not drawn after
var _keys := PackedStringArray()
var _pos := PackedVector3Array()
var _size := PackedVector3Array()


func setup(main_node: Node, scenery_view: SceneryView) -> void:
	main = main_node
	scenery = scenery_view
	name = "Groves"
	while not make_next():
		pass
	_material = SceneryAssets.grove_material(main)
	_glass = SceneryAssets.glass_material(main, "tree_glasswood", true)
	for biome in SceneryView.FOREST_BIOMES:
		for kind in KINDS:
			_keys.append("grove/%d/%d" % [biome, kind])
			_pos.append(Vector3.ZERO)
			_size.append(Vector3(1.0, 30.0, 1.0))


func clear() -> void:
	_reap(false)   # what is still being placed is not waited for: it belongs to the lot before (scenery_view.gd)
	_lot += 1
	_tiles.clear()
	_pending.clear()
	_lock.lock()
	_done.clear()
	_lock.unlock()
	_assign.clear()
	_wanted.clear()
	_sig = ""
	instances = 0
	for k in _nodes:
		(_nodes[k] as MultiMeshInstance3D).multimesh.instance_count = 0
		(_nodes[k] as MultiMeshInstance3D).visible = false


func _exit_tree() -> void:
	_reap(true)


# Whether every grove in view stands (for captures).
func settled() -> bool:
	return _wanted.is_empty() and _pending.is_empty() and _tasks.is_empty() and _clearing < 0


# A step a frame, from scenery_view while the land has its scenery. `draw_at` is its draw anchor.
func step(draw_at: Vector3, clearances: int) -> void:
	_collect()
	_clear_ground(clearances)
	var now := Time.get_ticks_msec()
	if now - _scan_ms >= RESCAN_S * 1000.0:
		_scan_ms = now
		_scan()
	if now - _rebuild_ms >= REBUILD_MS:
		_rebuild_ms = now
		_rebuild(draw_at)
	var n := 0
	while n < TILES_PER_FRAME and _tasks.size() < MAX_TASKS and not _wanted.is_empty():
		var key: Vector3i = _wanted.pop_front()[1]
		if not _pending.has(key):
			_sample(key, clearances)
			n += 1


func _scan() -> void:
	var km := scenery._planet_km
	var reach := TO_KM * GraphicsQuality.range_scale()
	var tile_km := km * 0.785398163 * (2.0 / TILES)
	var tile_reach := tile_km * 0.75
	_wanted = []
	if main.rig.dist * km > 3.0 * reach or GroundKind.cells().is_empty():
		_assign = {}
		return
	var eye: Vector3 = main.rig.eye()
	var home := SceneryView._dir_to_tile(eye.normalized(), TILES)
	if home.x != _split.x or absi(home.y - _split.y) >= 2 or absi(home.z - _split.z) >= 2:
		_split = home
	var span := int(ceil((reach + tile_reach) / tile_km))
	var keys: Array[Vector3i] = []
	var dirs := PackedVector3Array()
	for dj in range(-span, span + 1):
		for di in range(-span, span + 1):
			var key := Vector3i(home.x, home.y + di, home.z + dj)
			if key.y >= 0 and key.z >= 0 and key.y < TILES and key.z < TILES:
				keys.append(key)
				dirs.append(_centre(key))
	var where: PackedVector3Array = main.sim.surface_points(Vector3.UP, 0.0, dirs, main.globe.exaggeration_now, true)
	if where.size() != keys.size():
		return
	var planes: Array[Plane] = main.rig.frustum()
	var r := tile_reach * 1.15 / km
	_assign = {}
	for n in keys.size():
		var d := eye.distance_to(where[n]) * km
		if d - tile_reach > reach or d + tile_reach < FROM_KM * GraphicsQuality.range_scale() - FROM_BLEND_KM:
			continue
		var seen := true
		for pl in planes:
			if pl.distance_to(where[n]) > r:
				seen = false
				break
		if not seen:
			continue
		var mask: int = main.region_view.ground_stamp(keys[n].x, LEVEL, keys[n].y, keys[n].z)
		if mask < 0:
			continue   # the ground there is still coming
		_assign[keys[n]] = true
		if not _pending.has(keys[n]) and (not _tiles.has(keys[n]) or _tiles[keys[n]]["mask"] != mask):
			_wanted.append([d, keys[n]])
	_wanted.sort_custom(func(a, b): return a[0] < b[0])
	if _tiles.size() > MAX_TILES:
		for key in _tiles.keys():
			if not _assign.has(key):
				_tiles.erase(key)


static func _centre(key: Vector3i) -> Vector3:
	var step_uv := 2.0 / TILES
	return SceneryView._cube_dir(key.x, -1.0 + (float(key.y) + 0.5) * step_uv, -1.0 + (float(key.z) + 0.5) * step_uv)


func _sample(key: Vector3i, clearances: int) -> void:
	_pending[key] = true
	var job := {"key": key, "sim": main.sim, "geo": scenery._geo_key, "biomes": scenery._biomes, "planet_km": scenery._planet_km,
		"exaggeration": main.globe.exaggeration_now, "centre": _centre(key), "cleared": clearances, "lot": _lot,
		"mask": main.region_view.ground_stamp(key.x, LEVEL, key.y, key.z), "wonders": main.wonders.maps,
		"sea_m": float(main.state.get("params", {}).get("ocean_level_m", 0.0))}
	_tasks.append(WorkerThreadPool.add_task(_place.bind(job), false, "grove tile"))


# On a worker: the groves of a tile, by the corners of a grid laid over the drawn ground.
func _place(job: Dictionary) -> void:
	var key: Vector3i = job["key"]
	var sim: SimCore = job["sim"]
	var km: float = job["planet_km"]
	var side := STEPS + 1
	var step_uv := 2.0 / TILES / STEPS
	var u0 := -1.0 + float(key.y) * (2.0 / TILES)
	var v0 := -1.0 + float(key.z) * (2.0 / TILES)
	var dirs := PackedVector3Array()
	dirs.resize(side * side)
	for j in side:
		for i in side:
			dirs[j * side + i] = SceneryView._cube_dir(key.x, u0 + i * step_uv, v0 + j * step_uv)
	var samples: Array = sim.land_samples(Vector3.UP, 0.0, dirs, float(job["exaggeration"]))
	var cells: PackedInt32Array = sim.map_samples(dirs, false).get("cells", PackedInt32Array())
	var pts: PackedVector3Array = samples[0]
	var height: PackedFloat32Array = samples[1]
	var items := {}
	var centre: Vector3 = job["centre"]
	var unit := SceneryAssets.KM_PER_M / km
	var km_scale := km * 0.785398163
	var spacing := km_scale * step_uv
	var lo := Vector3.INF
	var hi := -Vector3.INF
	var wonders := WondersView.near(job["wonders"], centre, spacing * STEPS / km)
	if cells.size() == pts.size():
		for j in STEPS:
			for i in STEPS:
				var at := j * side + i
				var biome := SceneryView._biome(job["biomes"], cells[at])
				if not wonders.is_empty():
					var held := WondersView.at(wonders, pts[at].normalized())
					if held.x >= 0.0 and SceneryView._hash3(key.y * 41 + i, key.z * 43 + j, 83) < held.y:
						biome = WondersView.GLASS_ROW if int(held.x) == WondersView.GLASSWOOD else -1
				if biome not in SceneryView.FOREST_BIOMES:
					continue
				var h := height[at] - float(job["sea_m"])
				var hx := height[at + 1]
				var hy := height[at + side]
				if minf(h, minf(hx, hy) - float(job["sea_m"])) < 4.0 or h > 3000.0:
					continue
				var slope := maxf(absf(hx - height[at]), absf(hy - height[at])) / spacing
				if slope > 300.0:
					continue
				# The fine tiles' own stands and glades (scenery_view.gd _place), so none closes or opens as they give way.
				var px := (u0 + (i + 0.5) * step_uv) * km_scale
				var py := (v0 + (j + 0.5) * step_uv) * km_scale
				var stand := lerpf(0.55, 1.4, SceneryView._vnoise(px, py, 0.12, 113)) * lerpf(0.7, 1.3, SceneryView._vnoise(px, py, 0.8, 127)) \
					* (1.0 - 0.85 * smoothstep(0.76, 0.9, SceneryView._vnoise(px, py, 0.45, 107))) \
					* (1.0 - smoothstep(180.0, 300.0, slope)) * (1.0 - smoothstep(2300.0, 3000.0, h))
				var o: Vector3 = pts[at]
				var x: Vector3 = pts[at + 1] - o
				var z: Vector3 = pts[at + side] - o
				var up := o.normalized()
				var near_river: bool = float((sim.river_nearest(o) as Array)[0]) < spacing * 1.6
				var stems := grove_stems(biome)
				var seed := SceneryView._hash3(key.y * 31 + i, key.z * 57 + j, 61) * 0.999
				var mask := 0
				for t in TREES:
					if SceneryView._hash3(key.y * 97 + i, key.z * 89 + j, 401 + t) > stand:
						continue
					var stem := turned(stems[t], seed)
					if near_river and sim.river_clearance(o + x * stem.x + z * stem.y) < RIVER_KM:
						continue
					mask |= 1 << t
				if mask == 0:
					continue
				var item := "grove/%d/%d" % [biome, int(SceneryView.kind_of_stand(px, py) * (KINDS - 0.001))]
				var rows: PackedFloat32Array = items.get(item, PackedFloat32Array())
				var root := o - centre - up * (unit * 1.5)
				var y := up * (unit * SceneryView.growth_of_stand(px, py))
				rows.append_array([x.x, y.x, z.x, root.x, x.y, y.y, z.y, root.y, x.z, y.z, z.z, root.z,
					float(cells[at]), float(biome + 16 * mask), seed,
					float(SceneryView.CLEARABLE | (SceneryView.DECIDUOUS if biome in SceneryView.DECIDUOUS_BIOMES else 0))])
				items[item] = rows   # (a packed array out of a dictionary is a copy)
				lo = lo.min(o)
				hi = hi.max(o)
	var bounds := AABB(lo, hi - lo).grow(spacing * 1.5 / km) if not items.is_empty() else AABB()
	var tile := {"items": items, "bounds": bounds, "centre": centre, "mask": job["mask"], "geo": job["geo"], "lot": job["lot"], "cleared": job["cleared"]}
	tile["draw"] = _opened(sim, tile)
	_lock.lock()
	if not _done.has(key) or int(_done[key]["lot"]) <= int(job["lot"]):
		_done[key] = tile
	_lock.unlock()


# On a worker: a tile's groves, less those where something is built.
func _opened(sim: SimCore, tile: Dictionary) -> Dictionary:
	if (tile["items"] as Dictionary).is_empty():
		return {}
	return sim.scenery_filter_clearances(tile["bounds"], _keys, _pos, _size, tile["items"], tile["centre"])["items"]


# While time runs, villages build every few moments. The tiles in view look at their ground again on a
# worker, all in one go, and only those that did lose or regain a grove are drawn anew.
func _clear_ground(clearances: int) -> void:
	if _clearing >= 0:
		if not WorkerThreadPool.is_task_completed(_clearing):
			return
		WorkerThreadPool.wait_for_task_completion(_clearing)
		_clearing = -1
		for key in _clearing_job["tiles"]:
			var tile: Dictionary = _clearing_job["tiles"][key]
			if not _tiles.has(key) or _tiles[key]["id"] != tile["id"]:
				continue
			_tiles[key]["cleared"] = _clearing_job["cleared"]
			if _groves_in(_clearing_job["draw"][key]) != _groves_in(tile["draw"]):
				_serial += 1
				_tiles[key]["draw"] = _clearing_job["draw"][key]
				_tiles[key]["id"] = _serial
		_clearing_job = {}
	var stale := {}
	for key in _assign:
		if _tiles.has(key) and _tiles[key]["cleared"] != clearances:
			stale[key] = _tiles[key].duplicate()
	if stale.is_empty():
		return
	var job := {"tiles": stale, "cleared": clearances, "draw": {}, "sim": main.sim}
	_clearing_job = job
	_clearing = WorkerThreadPool.add_task(func():
		for key in job["tiles"]:
			job["draw"][key] = _opened(job["sim"], job["tiles"][key])
	, false, "grove clearings")


static func _groves_in(draw: Dictionary) -> int:
	var n := 0
	for item in draw:
		n += (draw[item] as PackedFloat32Array).size()
	return n


func _reap(all: bool) -> void:
	if all and _clearing >= 0:
		WorkerThreadPool.wait_for_task_completion(_clearing)
		_clearing = -1
		_clearing_job = {}
	var left: Array = []
	for id in _tasks:
		if all or WorkerThreadPool.is_task_completed(id):
			WorkerThreadPool.wait_for_task_completion(id)
		else:
			left.append(id)
	_tasks = left


func _collect() -> void:
	_reap(false)
	_lock.lock()
	var done := _done
	_done = {}
	_lock.unlock()
	for key in done:
		if done[key]["lot"] != _lot:
			continue
		_pending.erase(key)
		if done[key]["geo"] == scenery._geo_key:
			_serial += 1
			done[key]["id"] = _serial
			_tiles[key] = done[key]


# The tiles in view, joined into a buffer for each kind of grove and quarter of the ground round the camera
# (the quarters behind the player are culled whole).
func _rebuild(draw_at: Vector3) -> void:
	var live := []
	var ids := PackedInt32Array([_split.x, _split.y, _split.z])
	for key in _assign:
		if _tiles.has(key):
			live.append(key)
			ids.append(_tiles[key]["id"])
	var sig := "%d|%s" % [hash(ids), draw_at]
	if sig == _sig:
		return
	_sig = sig
	var bufs := {}
	for key: Vector3i in live:
		var tile: Dictionary = _tiles[key]
		var quarter := (1 if key.y >= _split.y else 0) | (2 if key.z >= _split.z else 0)
		for item in tile["draw"]:
			var k := "%s/%d" % [item, quarter]
			if not bufs.has(k):
				bufs[k] = [[], PackedVector3Array(), tile["bounds"]]
			bufs[k][0].append(tile["draw"][item])
			bufs[k][1].append((tile["centre"] as Vector3) - draw_at)
			bufs[k][2] = (bufs[k][2] as AABB).merge(tile["bounds"])
	instances = 0
	for k in bufs:
		var node := _node(k)
		node.position = draw_at
		var count: int = main.sim.upload_place_multimesh(node.multimesh, bufs[k][0], bufs[k][1])
		var box: AABB = bufs[k][2]
		box.position -= draw_at
		node.custom_aabb = box
		node.visible = count > 0
		instances += count
	for k in _nodes:
		if not bufs.has(k):
			(_nodes[k] as MultiMeshInstance3D).visible = false


func _node(k: String) -> MultiMeshInstance3D:
	if _nodes.has(k):
		return _nodes[k]
	var node := MultiMeshInstance3D.new()
	node.name = k.replace("/", "_")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = grove_mesh(int(k.get_slice("/", 1)), int(k.get_slice("/", 2)))
	node.multimesh = mm
	node.material_override = _material if int(k.get_slice("/", 1)) != WondersView.GLASS_ROW else _glass
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(node)
	_nodes[k] = node
	_set_range(node)
	return node


func apply_quality() -> void:
	for k in _nodes:
		_set_range(_nodes[k])
	_scan_ms = 0


func _set_range(node: MultiMeshInstance3D) -> void:
	var s := GraphicsQuality.range_scale() / scenery._planet_km
	node.set_instance_shader_parameter("lod_near", FROM_KM * s)
	node.set_instance_shader_parameter("lod_far", TO_KM * s)
	node.set_instance_shader_parameter("foliage_blend", Vector2(FROM_BLEND_KM * s, 0.0))
	node.set_instance_shader_parameter("fade_out", FADE_KM * s)
	for m in [_material, _glass]:
		m.set_shader_parameter("tree_unit", SceneryAssets.KM_PER_M / scenery._planet_km)


# Where a biome's grove has its stems, along its two axes (0..1): five by four, each moved within its place.
static func grove_stems(biome: int) -> PackedVector2Array:
	var out := PackedVector2Array()
	for t in TREES:
		out.append(Vector2((t % 5 + 0.12 + 0.76 * SceneryView._hash3(t, biome, 501)) / 5.0,
			(floorf(t / 5.0) + 0.12 + 0.76 * SceneryView._hash3(t, biome, 503)) / 4.0))
	return out


# A stem's place in the grove numbered `seed` (0..1), as foliage_body.gdshaderinc turns it.
static func turned(at: Vector2, seed: float) -> Vector2:
	var turn := int(seed * 8.0) & 7
	if turn & 1:
		at.x = 1.0 - at.x
	if turn & 2:
		at.y = 1.0 - at.y
	return Vector2(at.y, at.x) if turn & 4 else at


static var _meshes := {}              # Vector2i(biome, kind) -> ArrayMesh, for the rest of the run
static var _cards := {}               # a tree's card -> {half, top, foot, u_lo, u_hi}


# Makes one more grove; true once all are made. They are made before the land is seen: a card is measured by
# reading it back from the graphics card, which waits for everything that is being drawn. Made where a wood
# first came into view, a grove stopped the picture for a tenth of a second or two.
static func make_next() -> bool:
	for biome in SceneryView.FOREST_BIOMES:
		for kind in KINDS:
			if not _meshes.has(Vector2i(biome, kind)):
				grove_mesh(biome, kind)
				return false
	return true


static func _card(key: String) -> Dictionary:
	if _cards.has(key):
		return _cards[key]
	var it := {}
	var card := SceneryAssets.mesh(key)
	if card != null:
		var a := card.surface_get_arrays(0)
		var v: PackedVector3Array = a[Mesh.ARRAY_VERTEX]
		var uv: PackedVector2Array = a[Mesh.ARRAY_TEX_UV]
		it = {"half": 0.0, "top": 0.0, "foot": INF, "u_lo": Vector2.INF, "u_hi": -Vector2.INF}
		for n in v.size():
			it.half = maxf(it.half, Vector2(v[n].x, v[n].z).length())
			it.top = maxf(it.top, v[n].y)
			it.foot = minf(it.foot, v[n].y)
			it.u_lo = (it.u_lo as Vector2).min(uv[n])
			it.u_hi = (it.u_hi as Vector2).max(uv[n])
	_cards[key] = it
	return it


# A grove: the biome's own mix of trees (SceneryView.PLANTS), a card each, mostly from one stand's part of it.
static func grove_mesh(biome: int, kind: int) -> ArrayMesh:
	var key := Vector2i(biome, kind)
	if not _meshes.has(key):
		_meshes[key] = _make(biome, kind)
	return _meshes[key]


# A grove of glass: the trees' own farthest model, whole, since there is no picture of glass that would turn with the light.
static func _make_glass(kind: int) -> ArrayMesh:
	var verts := PackedVector3Array()
	var normals := PackedVector3Array()
	var uvs := PackedVector2Array()
	var colours := PackedColorArray()
	var stem := PackedFloat32Array()
	var index := PackedInt32Array()
	var stems := grove_stems(WondersView.GLASS_ROW)
	for t in TREES:
		var pick := SceneryView._hash3(t, kind, 521)
		var a := SceneryAssets.mesh("tree_glasswood/%s/CARD" % ("mature" if pick < 0.6 else ("old" if pick < 0.86 else "young"))).surface_get_arrays(0)
		var v: PackedVector3Array = a[Mesh.ARRAY_VERTEX]
		var base := verts.size()
		for i in v.size():
			verts.append(v[i] * GLASS_SIZE)
			uvs.append(Vector2.ZERO)
			stem.append_array([stems[t].x, stems[t].y, SceneryView._hash3(t, kind, 509), float(t)])
		normals.append_array(a[Mesh.ARRAY_NORMAL])
		colours.append_array(a[Mesh.ARRAY_COLOR])
		for i in (a[Mesh.ARRAY_INDEX] as PackedInt32Array):
			index.append(base + i)
	return _laid_out(verts, normals, uvs, colours, stem, index)


static func _make(biome: int, kind: int) -> ArrayMesh:
	if biome == WondersView.GLASS_ROW:
		return _make_glass(kind)
	var plants: Array = SceneryView.PLANTS[biome][1]
	var total := 0.0
	for e in plants:
		total += float(e[2])
	var verts := PackedVector3Array()
	var normals := PackedVector3Array()
	var uvs := PackedVector2Array()
	var colours := PackedColorArray()
	var stem := PackedFloat32Array()
	var index := PackedInt32Array()
	var stems := grove_stems(biome)
	for t in TREES:
		var pick := SceneryView.in_stand((kind + 0.5) / KINDS, (t + 0.5) / TREES, SceneryView._hash3(t, biome, 511)) * total
		var e: Array = plants[-1]
		for p in plants:
			pick -= float(p[2])
			if pick <= 0.0:
				e = p
				break
		var card := _card("%s/%s/CARD" % [e[0], e[1]])
		if card.is_empty():
			continue
		var half: float = card.half
		var top: float = card.top
		var foot: float = card.foot
		var u_lo: Vector2 = card.u_lo
		var u_hi: Vector2 = card.u_hi
		var base := verts.size()
		var at := stems[(t * 7) % TREES]   # the mix is walked in order: strew it
		var own := SceneryView._hash3(t, biome, 509)
		var hy := maxf(0.5 * (top - foot), 1e-4)
		var nz := clampf(hy / (hy + maxf(half, 1e-4)), 0.05, 0.95)
		var nr := sqrt(maxf(1.0 - nz * nz, 1e-6)) * 0.70710678
		for c in 4:
			var right := c == 1 or c == 2
			var high := c >= 2
			verts.append(Vector3(half if right else -half, top if high else foot, 0.0) * SIZE)
			normals.append(Vector3(nr if right else -nr, nr if high else -nr, nz))
			uvs.append(Vector2(u_hi.x if right else u_lo.x, u_lo.y if high else u_hi.y))
			colours.append(Color(1.0 / 15.0, 1.0, 1.0 if e[0] == "tree_broadleaf" else 0.0, 0.5))
			stem.append_array([at.x, at.y, own, float((t * 7) % TREES)])
		index.append_array([base, base + 1, base + 2, base, base + 2, base + 3])
	return _laid_out(verts, normals, uvs, colours, stem, index)


# One corner of a grove, drawn as groves are: the graphics driver meets it behind the title (backstage.gd).
static func corner() -> MultiMesh:
	var three := func(v): return [v, v, v]
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = _laid_out(PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP]), PackedVector3Array(three.call(Vector3.UP)),
		PackedVector2Array(three.call(Vector2.ZERO)), PackedColorArray(three.call(Color.WHITE)), PackedFloat32Array([0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]),
		PackedInt32Array([0, 1, 2]))
	mm.instance_count = 1
	mm.set_instance_transform(0, Transform3D.IDENTITY)
	return mm


static func _laid_out(verts: PackedVector3Array, normals: PackedVector3Array, uvs: PackedVector2Array, colours: PackedColorArray,
		stem: PackedFloat32Array, index: PackedInt32Array) -> ArrayMesh:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_COLOR] = colours
	arrays[Mesh.ARRAY_CUSTOM0] = stem
	arrays[Mesh.ARRAY_INDEX] = index
	var out := ArrayMesh.new()
	out.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT)
	return out
