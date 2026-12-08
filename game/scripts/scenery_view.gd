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
# as silhouette cards, thinned, or not at all. All tiles in one band draw
# through one MultiMesh per mesh, so the draw calls don't grow with the land.
class_name SceneryView
extends Node3D

const TILE_KM := 20.0
const SPACING_KM := 1.2             # the sampling grid inside a tile (up to two trees a sample)
const TREE_BANDS := [24.0, 110.0, 320.0]   # km from the camera: LOD0, LOD1, CARD
const CARD_KEEP := 3                # in the card band, one tree in three
const COARSE_STEPS := 8             # a tile first wanted in the card band is sampled on this coarser grid (and again finely if it comes nearer)
const TILES_PER_FRAME := 1          # sampled per frame (the core's calls run on the main thread)
const RESCAN_S := 0.25
const REBUILD_S := 0.15             # new tiles and band changes are drawn at most this often
const UPLOAD_US := 1500             # buffer uploads a frame (µs)
const MAX_TILES := 1400             # tiles held before the farthest out of sight are forgotten

const DRY_MIN_M := 2.0              # a sample is land when the drawn ground stands this far above the sea
const TREE_RIVER_KM := 0.8          # a tree keeps this far from a river's bank (its crown is about 0.7 km across at the diorama scale)
const STONE_RIVER_KM := 0.4

const SWAY := 128
const CLEARABLE := 32
const DECIDUOUS := 256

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
const ROCKS := ["rounded", "slab", "split"]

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
var _assign := {}               # Vector2i -> band (0, 1, 2) for trees
var enabled := true
var instances_drawn := 0
var _dirty := false
var _rebuild_ms := 0
var _tile_serial := 0
var _seen_version := -1
var _uploads := {}                  # mesh key -> the tile parts its buffer is to hold (uploaded a few a frame)
var _mk_sig := {}               # mesh key -> the tiles and bands its buffer holds


func setup(main_node: Node) -> void:
	main = main_node
	name = "Scenery"
	SceneryAssets.load_all()
	var plant_mat := SceneryAssets.material(main, 0)
	var stone_mat := SceneryAssets.material(main, 3)
	for key in SceneryAssets.keys():
		var fam: String = key.get_slice("/", 0)
		if fam.begins_with("tree_"):
			_make(key, plant_mat)
		elif fam == "boulders" and not key.ends_with("CARD"):
			_make(key, stone_mat)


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
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	_mmi[key] = inst


func clear() -> void:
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
	instances_drawn = 0


func _process(_delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	_step()
	main._prof("scenery", t0)


func _step() -> void:
	var rv = main.region_view
	if not enabled or not rv.active or main.state.is_empty() or not main.state.get("locked", false) or not main.society_view.visible:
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
	var geo := "%s|%.1f|%d|%.3f|%d|%d|%d" % [str(rv.center), rv.radius_km, rv.side, main.globe.exaggeration_now,
		int(so.get("land_serial", 0)), int(main.state.get("grid_generation", -1)), main.society_view.river_mask.serial]
	if geo != _geo_key:
		clear()
		_geo_key = geo
		_frame = RegionView.frame_at(rv.center)
		_planet_km = main.state.get("params", {}).get("radius_km", 6371.0)
		_biomes = main.sim.get_texture_b()
	_collect()
	var cam: Camera3D = rv.camera
	if cam == null:
		return
	var now := Time.get_ticks_msec()
	if now - _scan_ms >= RESCAN_S * 1000.0 or cam.global_position.distance_to(_last_cam) * _planet_km > 5.0:
		_scan_ms = now
		_last_cam = cam.global_position
		var ts := Time.get_ticks_usec()
		_scan(cam)
		main._prof("scenery_scan", ts)
	if _dirty and now - _rebuild_ms >= REBUILD_S * 1000.0:
		_rebuild_ms = now
		_dirty = false
		_rebuild_if_changed()
	elif not _uploads.is_empty():
		_upload()
	_request()


# Local km (east, north of the patch centre) to a direction.
func _dir(x: float, y: float) -> Vector3:
	var up: Vector3 = _frame[0]
	var r := sqrt(x * x + y * y)
	if r < 1e-6:
		return up
	var a := r / _planet_km
	return (up * cos(a) + ((_frame[2] as Vector3) * x + (_frame[1] as Vector3) * y) * (sin(a) / r)).normalized()


# Which tiles are wanted, and at which band: those within the far band of the
# camera that the camera can see.
func _scan(cam: Camera3D) -> void:
	var rv = main.region_view
	var vp := get_viewport().get_visible_rect().size
	var cam_pos := cam.global_position
	# The camera's ground point in local km.
	var target: Vector3 = rv.target.normalized()
	var up: Vector3 = _frame[0]
	var tx := target.dot(_frame[2]) * _planet_km
	var ty := target.dot(_frame[1]) * _planet_km
	var far: float = TREE_BANDS[2]
	var reach := far + TILE_KM
	var i0 := int(floor((tx - reach) / TILE_KM))
	var i1 := int(floor((tx + reach) / TILE_KM))
	var j0 := int(floor((ty - reach) / TILE_KM))
	var j1 := int(floor((ty + reach) / TILE_KM))
	var patch_km: float = rv.radius_km
	var assign := {}
	var want: Array = []
	for i in range(i0, i1 + 1):
		for j in range(j0, j1 + 1):
			var cx := (i + 0.5) * TILE_KM
			var cy := (j + 0.5) * TILE_KM
			if sqrt(cx * cx + cy * cy) > patch_km + TILE_KM:
				continue
			var key := Vector2i(i, j)
			var centre: Vector3 = _tiles[key]["centre"] if _tiles.has(key) else _dir(cx, cy)
			var d := cam_pos.distance_to(centre) * _planet_km
			if d > far:
				continue
			if d > TILE_KM * 1.5:
				if cam.is_position_behind(centre):
					continue
				var s := cam.unproject_position(centre)
				var margin := vp * 0.35
				if s.x < -margin.x or s.y < -margin.y or s.x > vp.x + margin.x or s.y > vp.y + margin.y:
					continue
			var band := 0 if d < TREE_BANDS[0] else (1 if d < TREE_BANDS[1] else 2)
			assign[key] = band
			var fine := band < 2
			if not _pending.has(key) and (not _tiles.has(key) or (fine and _tiles[key].get("coarse", false))):
				want.append([d, key, fine])
	want.sort_custom(func(a, b): return a[0] < b[0])
	_wanted = want
	# Forget tiles well out of sight once many are held (they are sampled again if wanted).
	if _tiles.size() > MAX_TILES:
		for key in _tiles.keys():
			if not assign.has(key) and cam_pos.distance_to(_tiles[key]["centre"]) * _planet_km > far * 1.25:
				_tiles.erase(key)
	_assign = assign
	_dirty = true


func _request() -> void:
	var n := 0
	while n < TILES_PER_FRAME and not _wanted.is_empty():
		var w: Array = _wanted.pop_front()
		var key: Vector2i = w[1]
		if _pending.has(key) or (_tiles.has(key) and not (w[2] and _tiles[key].get("coarse", false))):
			continue
		var ts := Time.get_ticks_usec()
		_sample(key, w[2])
		main._prof("scenery_sample", ts)
		n += 1


# Samples a tile with the core (on this thread) and leaves the placing to a
# worker: finely, or for the card band only on a coarser grid (a quarter of
# the core's work; the far band thins its trees anyway).
func _sample(key: Vector2i, fine: bool) -> void:
	var dirs := PackedVector3Array()
	var steps := int(round(TILE_KM / SPACING_KM)) if fine else COARSE_STEPS
	var spacing := SPACING_KM if fine else TILE_KM / COARSE_STEPS
	var x0 := key.x * TILE_KM
	var y0 := key.y * TILE_KM
	for gy in steps:
		for gx in steps:
			var h := _hash3(key.x * 977 + gx, key.y * 613 + gy, 11)
			var h2 := _hash3(key.x * 389 + gx, key.y * 211 + gy, 29)
			dirs.append(_dir(x0 + (gx + 0.15 + 0.7 * h) * spacing, y0 + (gy + 0.15 + 0.7 * h2) * spacing))
	var rv = main.region_view
	var pts: PackedVector3Array = main.sim.surface_points(rv.center, rv.radius_km, dirs, main.globe.exaggeration_now, true)
	var ms: Dictionary = main.sim.map_samples(dirs)
	_pending[key] = true
	var job := {"key": key, "steps": steps, "spacing": spacing, "coarse": not fine, "pts": pts, "cells": ms.get("cells", PackedInt32Array()),
		"height": ms.get("height_m", PackedFloat32Array()), "biomes": _biomes, "planet_km": _planet_km,
		"patch_km": rv.radius_km, "centre": _dir(x0 + TILE_KM * 0.5, y0 + TILE_KM * 0.5), "geo": _geo_key,
		"rivers": main.society_view.river_mask, "sea_m": float(main.state.get("params", {}).get("ocean_level_m", 0.0)),
		"exaggeration": main.globe.exaggeration_now}
	WorkerThreadPool.add_task(_place.bind(job), false, "scenery tile")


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


# On a worker: where each tree and stone of a tile stands.
func _place(job: Dictionary) -> void:
	var key: Vector2i = job["key"]
	var steps: int = job["steps"]
	var pts: PackedVector3Array = job["pts"]
	var cells: PackedInt32Array = job["cells"]
	var height: PackedFloat32Array = job["height"]
	var biomes: PackedByteArray = job["biomes"]
	var planet_km: float = job["planet_km"]
	var unit := SceneryAssets.KM_PER_M / planet_km
	var items := {}
	var n := pts.size()
	if cells.size() != n or height.size() != n:
		_finish(job, items)
		return
	var spacing: float = job["spacing"]
	var coarse: bool = job["coarse"]
	# Sprint 14: land by the ground as drawn (the sample's own point), and clear of the drawn rivers.
	var rivers: RiverMask = job["rivers"]
	var sea_m: float = job["sea_m"]
	var per_m := float(job["exaggeration"]) / (planet_km * 1000.0)   # drawn radius per metre of height
	var wet := PackedByteArray()
	wet.resize(n)
	for k in n:
		wet[k] = 1 if (pts[k].length() - 1.0) / per_m - sea_m < DRY_MIN_M else 0
	# Each of a sample's two places; a coarse tile is the card band's already thinned share.
	var p_tree := spacing * spacing * 0.5 / (CARD_KEEP if coarse else 1)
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
		var placed := false
		# Trees: by the biome.
		if PLANTS.has(biome) and slope < 320.0:
			var spec: Array = PLANTS[biome]
			# Thinner on steep ground, none on cliffs or above the treeline.
			var density: float = spec[0] * (1.0 - smoothstep(180.0, 320.0, slope)) * (1.0 - smoothstep(2300.0, 3300.0, h))
			var up := at.normalized()
			var side := up.cross(Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT).normalized()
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
					if gx == 0 or gy == 0 or gx + 1 >= steps or gy + 1 >= steps or wet[idx - 1] == 1 or wet[idx + 1] == 1 \
							or wet[idx - steps] == 1 or wet[idx + steps] == 1:
						continue
				if not rivers.is_empty() and rivers.clearance(rivers.local_of(where)) < TREE_RIVER_KM:
					continue
				var pick := q2
				for e in spec[1]:
					pick -= float(e[2])
					if pick <= 0.0 or e == spec[1][-1]:
						var fam: String = e[0]
						var flags := SWAY | CLEARABLE
						if fam == "tree_broadleaf" and biome in DECIDUOUS_BIOMES:
							flags |= DECIDUOUS
						_add(items, "%s/%s" % [fam, e[1]], where, unit * lerpf(0.8, 1.25, q3), q3 * TAU, cell, biome, q1 / maxf(density * p_tree, 1e-4), flags)
						placed = true
						break
		# Boulders: on steep and high ground and in the deserts (not drawn in the card band).
		if not placed and not coarse:
			var dry := 1.0 if biome in [5, 6, 10] else 0.0
			var p_rock := 0.012 + 0.16 * smoothstep(120.0, 420.0, slope) + 0.06 * smoothstep(1500.0, 3000.0, h) + 0.035 * dry
			if r2 < p_rock and (rivers.is_empty() or rivers.clearance(rivers.local_of(at)) >= STONE_RIVER_KM):
				_add(items, "boulders/" + ROCKS[int(r3 * 2.999)], at, unit * lerpf(0.7, 1.7, r1), r1 * TAU, cell, biome, r3, 0)
	_finish(job, items)


static func _add(items: Dictionary, key: String, at: Vector3, s: float, yaw: float, cell: int, biome: int, seed: float, flags: int) -> void:
	var up := at.normalized()
	var ref := Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT
	var e := ref.cross(up).normalized()
	var nrt := up.cross(e)
	var right := (e * cos(yaw) + nrt * sin(yaw))
	var fwd := right.cross(up)
	var o := at - up * (s * 0.3)
	if not items.has(key):
		items[key] = PackedFloat32Array()
	var a: PackedFloat32Array = items[key]
	a.append_array([right.x * s, up.x * s, fwd.x * s, o.x,
		right.y * s, up.y * s, fwd.y * s, o.y,
		right.z * s, up.z * s, fwd.z * s, o.z,
		float(cell), float(biome), seed, float(flags)])
	items[key] = a


func _finish(job: Dictionary, items: Dictionary) -> void:
	_lock.lock()
	_done[job["key"]] = {"centre": job["centre"], "items": items, "geo": job["geo"], "coarse": job["coarse"]}
	_lock.unlock()


func _collect() -> void:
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
		# The card band's thinned copy, made once (a coarse tile is thinned already).
		var thin := {}
		for k in t["items"]:
			if not String(k).begins_with("tree_"):
				continue
			var a: PackedFloat32Array = t["items"][k]
			if t["coarse"]:
				thin[k] = a
				continue
			var b := PackedFloat32Array()
			var count := a.size() / 16
			for i in range(0, count, CARD_KEEP):
				b.append_array(a.slice(i * 16, i * 16 + 16))
			thin[k] = b
		t["thin"] = thin
		_tile_serial += 1
		t["id"] = _tile_serial      # names this tile's data in the buffers' signatures
		_tiles[key] = t
	_bands_key = ""  # new tiles: draw them
	_dirty = true


func _rebuild_if_changed() -> void:
	var ts := Time.get_ticks_usec()
	var keys := _assign.keys()
	keys.sort()
	var parts := PackedInt32Array()
	for k in keys:
		if _tiles.has(k):
			parts.append(_tiles[k]["id"])
			parts.append(_assign[k])
	var sig := "%d:%d" % [hash(parts), parts.size()]
	if sig == _bands_key:
		return
	_bands_key = sig
	var bufs := {}
	for k in keys:
		if not _tiles.has(k):
			continue
		var band: int = _assign[k]
		var t: Dictionary = _tiles[k]
		for item in t["items"]:
			var fam := String(item).get_slice("/", 0)
			var lod := ""
			var data: PackedFloat32Array
			if fam.begins_with("tree_"):
				lod = ["LOD0", "LOD1", "CARD"][band]
				data = t["thin"][item] if band == 2 else t["items"][item]
			else:
				if band >= 2:
					continue
				lod = "LOD0" if band == 0 else "LOD1"
				data = t["items"][item]
			var mk := "%s/%s" % [item, lod]
			if not bufs.has(mk):
				bufs[mk] = [[], []]
			bufs[mk][0].append(data)
			bufs[mk][1].append(t["id"])
	for mk in _mmi:
		var e: Array = bufs.get(mk, [[], []])
		var sig_mk := "%d:%d" % [hash(e[1]), (e[1] as Array).size()]
		if sig_mk == _mk_sig.get(mk, "-"):
			_uploads.erase(mk)
			continue  # the same tiles at the same band: the buffer stands
		_mk_sig[mk] = sig_mk
		_uploads[mk] = e[0]
	main._prof("scenery_rebuild", ts)
	_upload()


# Uploads the changed buffers for up to UPLOAD_US a frame: a long frame lets
# the GPU slow its clock, and the frames after it pay for that.
func _upload() -> void:
	var ts := Time.get_ticks_usec()
	while not _uploads.is_empty() and Time.get_ticks_usec() - ts < UPLOAD_US:
		var mk: String = _uploads.keys()[0]
		var parts: Array = _uploads[mk]
		_uploads.erase(mk)
		var mm: MultiMesh = (_mmi[mk] as MultiMeshInstance3D).multimesh
		var b := PackedFloat32Array()  # (packed arrays copy on access: join into a local)
		for part in parts:
			b.append_array(part)
		var count := b.size() / 16
		instances_drawn += count - mm.instance_count
		if mm.instance_count != count:
			mm.instance_count = count
		if count > 0:
			mm.buffer = b
	main._prof("scenery_upload", ts)
