# The ground kind (A Richer Landscape): one kind of ground per display cell,
# derived from slow, real fields of the snapshot (height above the sea, the
# slope, the annual climate, the ice, the volcanoes and the big rivers). It
# drives how the terrain shader colours the ground and which rocks and ground
# cover the scenery places. It is decoration only: the simulation never reads
# it. docs/ground-kind.md lists every kind with its inputs and thresholds.
#
# Deterministic: the same save gives the same bytes. It is rebuilt only when
# the land or the grid changes (a new or loaded planet, reshaped land, moved
# rivers, edited plates), never with the seasons, so the same place always
# looks the same.
#
# Worker threads: take cells() on the main thread and pass the array into the
# job; do not call the statics from a thread.
class_name GroundKind
extends RefCounted

# Published to the SCENERY agent and saved in nothing: never reorder, only append.
enum { LOAM, PEAT, SAND, SALT, SANDSTONE, LIMESTONE, GRANITE, BASALT, MORAINE, ALLUVIUM, SHINGLE }
const COUNT := 11
const NAMES := ["loam", "peat", "sand", "salt", "sandstone", "limestone", "granite", "basalt", "moraine",
	"alluvium", "shingle"]

# Thresholds (docs/ground-kind.md explains each).
const ROCK_SLOPE := 10.0        # m per km: bare rock at and above (texture C's slope, a cell's mean)
const ROCK_HEIGHT := 2600.0     # m above the sea: bare rock at and above
const FLAT_SLOPE := 5.0         # m per km: flat enough for peat and river plains
const SHORE_HEIGHT := 60.0      # m above the sea: a cell this low is mostly shore
const SHINGLE_SLOPE := 4.0      # m per km: a shore steeper than this is shingle, not sand
const SHINGLE_T := 4.0          # annual mean temperature (C): cold shores are shingle
const DELTA_MM := 1400.0        # annual precipitation: a low shore this wet is silt, not sand
const DRY_MM := 300.0           # annual precipitation: dry ground (sand, sandstone)
const SALT_MM := 180.0          # annual precipitation: salt pans on the flattest, lowest dry ground
const SALT_SLOPE := 0.9         # m per km
const SALT_HEIGHT := 700.0      # m above the sea
const PEAT_MM := 800.0          # annual precipitation: peat on wet, cool flats
const PEAT_T := 10.0            # annual mean temperature (C): peat below
const KARST_MM := 650.0         # limestone where rock is warm and wet enough to dissolve
const KARST_T := 6.0
const COLD_T := -1.5            # annual mean temperature (C): glacial till (moraine) below
const ICE_TILL := 0.45          # mean ice or snow cover (the year round) at which till shows
const ICE_SHEET := 0.6          # mean ice cover over bedrock (granite) under the sheet
const VOLCANO_KM := 45.0        # basalt within this distance of a volcano or hotspot
const ASH_KM := 130.0           # volcanic influence (texture B) fades out at this distance
const BASALT_SHARE := 0.62      # influence above which the ground is basalt
const BASALT_SHORE := 0.2       # volcanic reading above which a low shore is basalt (black sand, dark rock)
const READING_KM := 150.0       # the sim's volcanic reading falls to 0 this far from a volcano ...
const READING_GRID_KM := 55.0   # ... measured on its plate grid, whose cells lie about 110 km apart
const READING_STRENGTH := [1.0, 0.75, 0.6]  # its strength by volcano kind: arc, rift, hotspot
const RIVER_KM3 := 0.5          # annual flow of a reach (km3) whose plain counts as alluvium
const ALLUVIUM_SHARE := 0.35    # river influence above which flat ground is alluvium
const WET_BIN_MM := 10.0        # wetness: the precipitation histogram's bin (mm a year)

static var _cells := PackedByteArray()
static var _wetness := PackedByteArray()
static var _ring_for := ""      # the grid the cached triangles belong to
static var _triangles := PackedInt32Array()  # the grid's cell triangles (neighbours), cached per grid
static var _texture: ImageTexture
static var _task := -1          # request()'s worker task
static var _task_key := ""
static var _task_result := {}
static var _key := ""
static var serial := 0          # bumped by every install of new kinds


# Starts computing the kinds if the land changed: the snapshot's fields are
# read here (SimCore's getters are main-thread only), the sampling and the
# classifying run on a worker (map_samples holds its own snapshot), and poll() installs the result. Main thread only. False when
# it could not start yet (another computation runs, or no data): ask again.
static func request(sim, state: Dictionary) -> bool:
	var key := _key_of(state)
	if key == "" or key == _key or key == _task_key:
		return true
	if _task >= 0:
		return false
	var inputs := _gather(sim, state)
	if inputs.is_empty():
		return false
	_task_key = key
	_task_result = {}
	_task = WorkerThreadPool.add_task(func(): _task_result = _classify(inputs), false, "ground kinds")
	return true


# Installs kinds computed by request(); true when new kinds went in. Main thread only.
static func poll() -> bool:
	if _task < 0 or not WorkerThreadPool.is_task_completed(_task):
		return false
	WorkerThreadPool.wait_for_task_completion(_task)
	_task = -1
	var key := _task_key
	_task_key = ""
	var result := _task_result
	_task_result = {}
	if key == "":
		return false  # computed for a planet forgotten since
	return _install(result, key)


static func _key_of(state: Dictionary) -> String:
	if not state.get("has_planet", false):
		return ""
	var so: Dictionary = state.get("society", {})
	var params: Dictionary = state.get("params", {})
	var shaped := 0 if state.get("locked", false) else int(state.get("terrain_serial", 0))
	return "%d|%d|%d|%d|%d|%d|%d|%.1f|%d" % [shaped, int(state.get("planet_serial", 0)), int(state.get("grid_generation", -1)),
		int(state.get("cell_count", 0)), int(so.get("land_serial", 0)), int(so.get("river_moves_made", 0)),
		int(state.get("tectonic_serial", 0)), float(params.get("ocean_level_m", 0.0)), int(state.get("seed", 0))]


static func _install(result: Dictionary, key: String) -> bool:
	if result.is_empty():
		return false
	var img: Image = result["image"]
	if _texture != null and _texture.get_size() == Vector2(img.get_size()):
		_texture.update(img)
	else:
		_texture = ImageTexture.create_from_image(img)
	_cells = result["cells"]
	_wetness = result["wetness"]
	_key = key
	serial += 1
	return true


# What the kinds are computed from, read from the snapshot (main thread: the
# getters read SimCore's held snapshot). Empty when it has no data yet.
static func _gather(sim, state: Dictionary) -> Dictionary:
	var params: Dictionary = state.get("params", {})
	var w: int = sim.get_texture_width()
	var h: int = sim.get_texture_height()
	var n: int = int(state.get("cell_count", 0))
	if h <= 0 or n <= 0 or n > w * h:
		return {}
	var planet_km := float(params.get("radius_km", 6371.0))
	var spacing_km := sqrt(4.0 * PI * planet_km * planet_km / float(n))
	return {"w": w, "h": h, "n": n, "sea": float(params.get("ocean_level_m", 0.0)),
		"a": sim.get_texture_a(), "b": sim.get_texture_b(), "c": sim.get_texture_c(),
		"sim": sim, "planet_km": planet_km, "spacing_km": spacing_km,
		"plates": sim.plate_info(), "rivers": sim.get_rivers(), "triangles": _grid_triangles(sim, state, n)}


# The kinds from gathered inputs (on a worker thread).
static func _classify(inputs: Dictionary) -> Dictionary:
	if inputs.is_empty():
		return {}
	var w: int = inputs["w"]
	var h: int = inputs["h"]
	var n: int = inputs["n"]
	var fa := _channels(inputs["a"], w, h)   # elevation m, temperature, precipitation, ice
	var fb := _channels(inputs["b"], w, h)   # biome, wind east, wind north, annual temperature
	var fc := _channels(inputs["c"], w, h)   # slope east, slope north (m/km), annual precipitation
	if fa.size() < n * 4 or fb.size() < n * 4 or fc.size() < n * 4:
		return {}
	var sea: float = inputs["sea"]
	var sim: RefCounted = inputs["sim"]
	var planet_km: float = inputs["planet_km"]
	var spacing_km: float = inputs["spacing_km"]
	var volcanic := _per_cell(_volcanic_samples(sim, inputs["plates"], planet_km, spacing_km), n)
	var river := _per_cell(_river_samples(sim, inputs["rivers"], planet_km, spacing_km), n)
	var reading := _per_cell(_reading_samples(sim, inputs["plates"], planet_km, spacing_km), n)

	var cells := PackedByteArray()
	cells.resize(n)
	var data := PackedByteArray()
	data.resize(w * h * 4)
	for c in n:
		var i := c * 4
		var above := fa[i] - sea
		var ice := fa[i + 3]
		var t := fb[i + 3]
		var se := fc[i]
		var sn := fc[i + 1]
		var slope := sqrt(se * se + sn * sn)
		var mm := fc[i + 2]
		var v := volcanic[c]
		var r := river[c]
		var k := LOAM
		if above <= 0.0:
			k = SHINGLE if slope > ROCK_SLOPE else (BASALT if reading[c] >= BASALT_SHORE else SAND)
		elif v >= BASALT_SHARE:
			k = BASALT
		elif ice >= ICE_SHEET:
			k = GRANITE
		elif r >= ALLUVIUM_SHARE and slope < FLAT_SLOPE * 1.6 and ice < ICE_TILL and above >= SHORE_HEIGHT * 0.5:
			k = ALLUVIUM
		elif t < COLD_T or ice >= ICE_TILL:
			k = GRANITE if slope >= ROCK_SLOPE * 1.5 else MORAINE
		elif slope >= ROCK_SLOPE or above >= ROCK_HEIGHT:
			if mm < DRY_MM * 1.5:
				k = SANDSTONE
			elif t >= KARST_T and mm >= KARST_MM and above < ROCK_HEIGHT:
				k = LIMESTONE
			else:
				k = GRANITE
		elif above < SHORE_HEIGHT * 2.0 and reading[c] >= BASALT_SHORE:
			k = BASALT     # a volcanic coast and its low hinterland: black sand and dark rock
		elif mm < SALT_MM and slope < SALT_SLOPE and above < SALT_HEIGHT and t > 0.0:
			k = SALT       # inland pans and coastal sabkhas alike
		elif above < SHORE_HEIGHT:
			if slope >= SHINGLE_SLOPE or t < SHINGLE_T:
				k = SHINGLE
			elif r > 0.0 or mm >= DELTA_MM:
				k = ALLUVIUM   # a wet coastal plain or a river's mouth: silt and mud
			else:
				k = SAND
		elif mm < DRY_MM:
			if slope < FLAT_SLOPE:
				k = SAND
			else:
				k = SANDSTONE
		elif mm >= PEAT_MM and t < PEAT_T and slope < FLAT_SLOPE:
			k = PEAT
		elif slope >= ROCK_SLOPE * 0.6 and t >= KARST_T and mm >= KARST_MM:
			k = LIMESTONE
		cells[c] = k
		data[i] = k
		data[i + 1] = clampi(int(round(fb[i])), 0, 255)
		data[i + 2] = clampi(int(round(v * 255.0)), 0, 255)
		data[i + 3] = clampi(int(round(r * 255.0)), 0, 255)
	return {"cells": cells, "image": Image.create_from_data(w, h, false, Image.FORMAT_RGBA8, data),
		"wetness": _wetness_of(fa, fb, fc, n, sea, inputs["triangles"])}


# Each land cell's annual precipitation ranked among its own biome's land
# cells on this planet (0 the driest, 255 the wettest), then averaged half and
# half with its land neighbours. The sea is 128.
static func _wetness_of(fa: PackedFloat32Array, fb: PackedFloat32Array, fc: PackedFloat32Array, n: int, sea: float,
		triangles: PackedInt32Array) -> PackedByteArray:
	var bins := 600  # 0 to 6,000 mm
	var hist := PackedInt32Array()  # 256 biome ids x bins, then each bin's running count below it
	hist.resize(256 * bins)
	var total := PackedInt32Array()
	total.resize(256)
	var biome := PackedInt32Array()
	biome.resize(n)
	for c in n:
		var b := clampi(int(round(fb[c * 4])), 0, 255)
		biome[c] = b
		if fa[c * 4] - sea > 0.0:
			hist[b * bins + clampi(int(fc[c * 4 + 2] / WET_BIN_MM), 0, bins - 1)] += 1
			total[b] += 1
	var below := PackedInt32Array()
	below.resize(256 * bins)
	for b in 256:
		if total[b] == 0:
			continue
		var run := 0
		for j in bins:
			below[b * bins + j] = run
			run += hist[b * bins + j]
	var raw := PackedFloat32Array()
	raw.resize(n)
	raw.fill(-1.0)
	for c in n:
		if fa[c * 4] - sea > 0.0:
			var b := biome[c]
			var x := clampf(fc[c * 4 + 2] / WET_BIN_MM, 0.0, bins - 0.001)
			var k := b * bins + int(x)
			raw[c] = (below[k] + hist[k] * fposmod(x, 1.0)) / float(total[b])
	# Neighbours: each triangle edge of the grid, counted from both its cells.
	var sum := PackedFloat32Array()
	sum.resize(n)
	var cnt := PackedFloat32Array()
	cnt.resize(n)
	for t in range(0, triangles.size() - 2, 3):
		var a := triangles[t]
		var b := triangles[t + 1]
		var c := triangles[t + 2]
		if a >= n or b >= n or c >= n:
			continue
		var ra := raw[a]
		var rb := raw[b]
		var rc := raw[c]
		if ra >= 0.0:
			if rb >= 0.0:
				sum[a] += rb
				cnt[a] += 1.0
				sum[b] += ra
				cnt[b] += 1.0
			if rc >= 0.0:
				sum[a] += rc
				cnt[a] += 1.0
				sum[c] += ra
				cnt[c] += 1.0
		if rb >= 0.0 and rc >= 0.0:
			sum[b] += rc
			cnt[b] += 1.0
			sum[c] += rb
			cnt[c] += 1.0
	var out := PackedByteArray()
	out.resize(n)
	for c in n:
		var v := raw[c]
		if v < 0.0:
			out[c] = 128
			continue
		if cnt[c] > 0.0:
			v = 0.5 * v + 0.5 * sum[c] / cnt[c]
		var w := clampi(int(round(v * 255.0)), 0, 255)
		out[c] = 129 if w == 128 else w   # 128 is the sea's: a land cell never takes it
	return out


# The grid's cell triangles (cell c is vertex c of the smooth globe mesh), read
# once per grid: main thread only.
static func _grid_triangles(sim, state: Dictionary, n: int) -> PackedInt32Array:
	var key := "%d|%d|%d" % [int(state.get("planet_serial", 0)), int(state.get("grid_generation", -1)), n]
	if key != _ring_for:
		var arrays: Array = sim.get_smooth_mesh_arrays()
		var idx = arrays[Mesh.ARRAY_INDEX] if arrays.size() == Mesh.ARRAY_MAX else null
		_triangles = idx if idx is PackedInt32Array else PackedInt32Array()
		_ring_for = key
	return _triangles


# The kinds, one byte a display cell (empty before the first install and after forget()).
static func cells() -> PackedByteArray:
	return _cells


# How wet each land cell is for its biome, one byte a display cell (0 the
# biome's dry end on this planet, 255 its wet end, 128 the sea); empty when
# cells() is.
static func wetness() -> PackedByteArray:
	return _wetness


# The same kinds for shaders, laid out like the snapshot's data textures
# (cell c at (c % 2048, c / 2048)), 8 bits a channel: R the kind, G the biome
# id, B volcanic influence (0 to 1), A big-river influence (0 to 1).
static func texture() -> Texture2D:
	return _texture


# Forgets the kinds (a new planet, or the view closing): waits for a
# computation still running and drops it, and the next request computes afresh.
static func forget() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
	_task_key = ""
	_task_result = {}
	_key = ""
	_cells = PackedByteArray()
	_wetness = PackedByteArray()
	_texture = null


# A half-float RGBA data texture as 32-bit floats, four a cell.
static func _channels(bytes: PackedByteArray, w: int, h: int) -> PackedFloat32Array:
	if bytes.size() < w * h * 8:
		return PackedFloat32Array()
	var img := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, bytes)
	img.convert(Image.FORMAT_RGBAF)
	return img.get_data().to_float32_array()


# Directions on a disc of `radius_km` around `at` (unit vector), `step_km` apart,
# with each one's distance from the centre (km) in `dist`.
static func _disc(at: Vector3, radius_km: float, step_km: float, planet_km: float, dirs: PackedVector3Array,
		dist: PackedFloat32Array) -> void:
	var up := at.normalized()
	var east := Vector3.UP.cross(up)
	if east.length() < 1e-4:
		east = Vector3.RIGHT
	east = east.normalized()
	var north := up.cross(east)
	var steps := int(ceil(radius_km / step_km))
	for y in range(-steps, steps + 1):
		for x in range(-steps, steps + 1):
			var d := Vector2(x, y) * step_km
			if d.length() > radius_km:
				continue
			dirs.append((up + (east * d.x + north * d.y) / planet_km).normalized())
			dist.append(d.length())


# Volcanic influence samples [cells, shares]: 1 at a volcano or hotspot, 0.7
# at VOLCANO_KM, fading to 0 at ASH_KM. A world without plates gives none.
static func _volcanic_samples(sim, info: Dictionary, planet_km: float, spacing_km: float) -> Array:
	var sites: Array = []
	for v in info.get("volcanoes", []):
		sites.append(v["direction"])
	for hs in info.get("hotspots", []):
		sites.append(hs)
	var dirs := PackedVector3Array()
	var dist := PackedFloat32Array()
	for at in sites:
		_disc(at, ASH_KM, spacing_km * 0.5, planet_km, dirs, dist)
	var share := PackedFloat32Array()
	share.resize(dist.size())
	for i in dist.size():
		# Basalt out to VOLCANO_KM, then the influence falls off to the ash's reach.
		share[i] = 1.0 - 0.3 * dist[i] / VOLCANO_KM if dist[i] <= VOLCANO_KM \
			else (1.0 - smoothstep(VOLCANO_KM, ASH_KM, dist[i])) * (BASALT_SHARE - 0.02)
	return _sampled(sim, dirs, share)


# The sim's volcanic reading (SimCore.ground_at's "volcanic"), samples [cells,
# shares]: strength by volcano kind, falling to 0 at READING_KM. The sim reads
# it on its coarser plate grid, so a display cell takes the value of the plate
# cell around it, up to READING_GRID_KM nearer the volcano; this matches that
# without calling ground_at (about 40 us a call) for every cell.
static func _reading_samples(sim, info: Dictionary, planet_km: float, spacing_km: float) -> Array:
	var dirs := PackedVector3Array()
	var share := PackedFloat32Array()
	for vo in info.get("volcanoes", []):
		var strength: float = READING_STRENGTH[clampi(int(vo.get("kind", 0)), 0, 2)]
		var dist := PackedFloat32Array()
		var at := dirs.size()
		_disc(vo["direction"], READING_KM + READING_GRID_KM, spacing_km * 0.7, planet_km, dirs, dist)
		share.resize(dirs.size())
		for i in dist.size():
			share[at + i] = strength * maxf(0.0, 1.0 - maxf(0.0, dist[i] - READING_GRID_KM) / READING_KM)
	return _sampled(sim, dirs, share)


# Big-river influence samples [cells, shares]: the cells a reach of RIVER_KM3
# or more runs through (more for bigger rivers), and their neighbours across
# the plain.
static func _river_samples(sim, r: Dictionary, planet_km: float, spacing_km: float) -> Array:
	var from: PackedVector3Array = r.get("from", PackedVector3Array())
	var to: PackedVector3Array = r.get("to", PackedVector3Array())
	var flow: PackedFloat32Array = r.get("flow_km3", PackedFloat32Array())
	var dirs := PackedVector3Array()
	var share := PackedFloat32Array()
	for i in mini(from.size(), mini(to.size(), flow.size())):
		if flow[i] < RIVER_KM3:
			continue
		var s := clampf(0.35 + 0.22 * log(flow[i] / RIVER_KM3) / log(4.0), 0.35, 1.0)
		var a := from[i].normalized()
		var b := to[i].normalized()
		var side := a.cross(b)
		if side.length() < 1e-9:
			continue
		side = side.normalized()
		# Along the reach, and one plain's width either side.
		var plain := spacing_km * clampf(s, 0.4, 0.9) / planet_km
		var steps := maxi(2, int(ceil(a.angle_to(b) * planet_km / (spacing_km * 0.5))))
		for j in steps:
			var m: Vector3 = a.slerp(b, float(j) / steps)
			dirs.append(m)
			share.append(s)
			dirs.append((m + side * plain).normalized())
			share.append(s * 0.75)
			dirs.append((m - side * plain).normalized())
			share.append(s * 0.75)
	return _sampled(sim, dirs, share)


static func _sampled(sim, dirs: PackedVector3Array, share: PackedFloat32Array) -> Array:
	if dirs.is_empty():
		return [PackedInt32Array(), share]
	var cells: PackedInt32Array = sim.map_samples(dirs, false).get("cells", PackedInt32Array())
	return [cells, share]


# Samples [cells, shares] to one value per cell (the largest share).
static func _per_cell(samples: Array, n: int) -> PackedFloat32Array:
	var out := PackedFloat32Array()
	out.resize(n)
	var cells: PackedInt32Array = samples[0]
	var share: PackedFloat32Array = samples[1]
	for i in mini(cells.size(), share.size()):
		var c := cells[i]
		if c >= 0 and c < n:
			out[c] = maxf(out[c], share[i])
	return out
