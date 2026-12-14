# Land glyphs for the high views: hand-inked trees where forests really stand, peaks on the real
# ranges, dunes on the deserts, reeds on the wetlands, shrub and acacia on the dry grasslands,
# hills on the uplands and wave strokes on open water. Each glyph stands on a point of a fixed
# lattice over the planet (so a pan never moves a glyph and a zoom never reshuffles them) and is
# chosen from what the simulation says is there: the cell's biome, the detailed height of that
# point (map_samples), the tree density the 3D forests use, and the land the peoples use.
#
# Density follows the zoom. The lattice comes in steps of the square root of two; the two steps
# nearest the screen's idea of "one glyph every twenty-odd spacings across" are drawn, crossfading,
# so a glyph is always a similar size on the screen and the map stays as sparse as it was. Nodes near
# a river, a settlement's symbol or the coast's sea keep clear, so the rivers, symbols and routes still read.
# The glyphs fade away over the globe (far) and into the terrain's own trees and stones (close).
# The layout is built a few hundred points a frame, off to the side, and swapped in when whole.
# Drawn by map_glyph.gdshader; the atlas is made by tools/map_atlas.py.
class_name MapGlyphs
extends Node3D

enum G { CONIFER, BROADLEAF, PALM, PEAK, SNOW_PEAK, HILLS, DUNES, MARSH, SHRUB, ACACIA, WAVES, TUFTS }

const S0_KM := 2.0                  # the finest lattice spacing
const STEP := 1.4142135
const LEVELS := 12                  # up to 2 * 1.41^11 = about 87 km
const PER_SCREEN := 22.0            # lattice spacings across the screen's height at the target
const WINDOW := 1.15                # the built window's radius, in camera distances
const CHUNK := 650                  # nodes classified a frame
const MAX_NODES := 9000
const NEAR_RADII := Vector2(0.0075, 0.026)   # about 48 and 165 km on an Earth: the terrain's own trees take over inside
const FAR_DIST := Vector2(0.30, 0.62)        # the globe takes over (camera distance to the target)
const RESYNC_MS := 20000            # the biomes follow a changing climate: cell facts are read again this often

# A glyph's size as a multiple of the lattice spacing, its opacity and its halo.
const SIZE_MUL := [0.95, 1.0, 1.0, 1.15, 1.15, 0.85, 1.2, 0.95, 0.85, 1.05, 1.15, 0.85]
const OPACITY := [0.9, 0.9, 0.9, 0.88, 0.88, 0.7, 0.72, 0.88, 0.82, 0.88, 0.32, 0.65]
const HALO := [0.0, 0.0, 0.0, 0.35, 0.35, 0.2, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]
const INK := [Vector3(0.06, 0.16, 0.09), Vector3(0.07, 0.17, 0.08), Vector3(0.10, 0.20, 0.08), Vector3(0.25, 0.17, 0.11),
	Vector3(0.25, 0.17, 0.11), Vector3(0.30, 0.22, 0.12), Vector3(0.50, 0.34, 0.16), Vector3(0.14, 0.26, 0.14),
	Vector3(0.20, 0.25, 0.10), Vector3(0.22, 0.18, 0.08), Vector3(0.80, 0.92, 0.98), Vector3(0.30, 0.32, 0.15)]
const LIT := [Vector3(0.20, 0.42, 0.22), Vector3(0.38, 0.58, 0.24), Vector3(0.52, 0.64, 0.22), Vector3(0.66, 0.57, 0.42),
	Vector3(0.95, 0.95, 0.93), Vector3(0.52, 0.50, 0.28), Vector3(0.95, 0.84, 0.58), Vector3(0.46, 0.62, 0.30),
	Vector3(0.58, 0.62, 0.28), Vector3(0.62, 0.62, 0.28), Vector3(0.9, 0.95, 1.0), Vector3(0.62, 0.64, 0.34)]
const SHADE := [Vector3(0.10, 0.26, 0.15), Vector3(0.20, 0.40, 0.15), Vector3(0.20, 0.46, 0.18), Vector3(0.42, 0.34, 0.27),
	Vector3(0.50, 0.45, 0.42), Vector3(0.36, 0.34, 0.18), Vector3(0.82, 0.66, 0.40), Vector3(0.28, 0.46, 0.22),
	Vector3(0.38, 0.46, 0.20), Vector3(0.40, 0.46, 0.20), Vector3(0.9, 0.95, 1.0), Vector3(0.45, 0.50, 0.25)]
# The 3D forests' own tree densities by biome (scenery_view.gd PLANTS), as a chance of a glyph.
const TREES := {4: 1.05, 8: 0.95, 9: 1.2, 13: 0.9, 14: 1.2}

var main: Node
var view: Node
var enabled := true
var _layers := {}                   # level -> {inst, mat, center, rho, count, weight}
var _job := {}
var _cells := {}                    # cell -> [biome, elevation, annual temperature, annual rain, ice]
var _cells_ms := 0
var _used := {}                     # cells the peoples use
var _planet_serial := -1
var _atlas: Texture2D
var _quad: ArrayMesh
var _lit_ms := 0
var builds := 0                      # layers built so far (the play-test driver reads it)


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "MapGlyphs"
	_atlas = load("res://assets/art/map/land_glyphs.png")
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3(-1, 0, -1), Vector3(1, 0, -1), Vector3(1, 0, 1),
		Vector3(-1, 0, -1), Vector3(1, 0, 1), Vector3(-1, 0, 1)])
	_quad = ArrayMesh.new()
	_quad.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)


func set_lighting(sun: Vector3, day_night: float, night_level: float) -> void:
	for l in _layers.values():
		var m: ShaderMaterial = l["mat"]
		m.set_shader_parameter("sun_dir", sun)
		m.set_shader_parameter("day_night", day_night)
		m.set_shader_parameter("night_level", night_level)
	_sun = [sun, day_night, night_level]


var _sun := [Vector3.RIGHT, 1.0, 0.03]


func _process(_delta: float) -> void:
	var rig = main.rig
	if rig == null or not enabled or not main.state.get("has_planet", false):
		visible = false
		return
	var d: float = rig.dist
	var far := 1.0 - smoothstep(FAR_DIST.x, FAR_DIST.y, d)
	if far <= 0.01 or d < NEAR_RADII.x * 1.2:
		visible = false
		return
	visible = true
	if int(main.state.get("planet_serial", 0)) != _planet_serial:
		_planet_serial = int(main.state.get("planet_serial", 0))
		_drop_all()
	var planet_km: float = view._planet_km()
	var tan_half := tan(deg_to_rad(rig.camera.fov) * 0.5)
	var ideal_km := 2.0 * d * planet_km * tan_half / PER_SCREEN
	var t := log(maxf(ideal_km, S0_KM) / S0_KM) / log(STEP)
	var lo := clampi(int(floor(t)), 0, LEVELS - 1)
	var mix_up := smoothstep(0.0, 1.0, t - float(lo)) if t < float(LEVELS - 1) else 0.0
	var want := {lo: 1.0 - mix_up}
	if mix_up > 0.0 and lo + 1 < LEVELS:
		want[lo + 1] = mix_up
	var exag: float = main.globe.exaggeration_now
	for level in want.keys():
		var l: Dictionary = _layers.get(level, {})
		var rho: float = clampf(WINDOW * d, 0.0004, 1.2)
		if l.is_empty() or (l["center"] as Vector3).angle_to(rig.target) > 0.28 * float(l["rho"]) or rho > float(l["rho"]) * 1.3:
			_request(level, rho)
	_step_job(planet_km)
	for level in _layers.keys():
		var l: Dictionary = _layers[level]
		var w: float = float(want.get(level, 0.0)) * far
		var inst: MultiMeshInstance3D = l["inst"]
		inst.visible = w > 0.004
		var m: ShaderMaterial = l["mat"]
		m.set_shader_parameter("fade", w)
		m.set_shader_parameter("exaggeration", exag)
		if not want.has(level):
			l["idle"] = int(l.get("idle", 0)) + 1
			if int(l["idle"]) > 240:
				inst.queue_free()
				_layers.erase(level)
		else:
			l["idle"] = 0


func _drop_all() -> void:
	for l in _layers.values():
		(l["inst"] as Node).queue_free()
	_layers.clear()
	_job.clear()
	_cells.clear()


func _request(level: int, rho: float) -> void:
	if not _job.is_empty():
		if int(_job["level"]) == level:
			return
		# One job at a time, the nearer-to-whole layer first: a job for another level waits its turn.
		return
	var center: Vector3 = main.rig.target
	_job = {"level": level, "center": center, "rho": rho, "stage": 0}


# --- the build -----------------------------------------------------------------------------------

func _step_job(planet_km: float) -> void:
	if _job.is_empty():
		return
	var now := Time.get_ticks_msec()
	if now - _cells_ms > RESYNC_MS:
		_cells.clear()
		_cells_ms = now
	var stage: int = _job["stage"]
	if stage == 0:
		_make_nodes(planet_km)
		_job["stage"] = 1
		_job["at"] = 0
		var f := RegionViewFrame.new(_job["center"])
		_job["frame"] = f
		_job["avoid"] = _avoid_buckets(planet_km, f)
		_job["land"] = main.sim.get_land_use() if _used.is_empty() or now - _lit_ms > 4000 else {}
		if not _job["land"].is_empty():
			_used.clear()
			for c in _job["land"].get("cells", PackedInt32Array()):
				_used[int(c)] = true
			_lit_ms = now
		return
	var nodes: PackedVector3Array = _job["nodes"]
	var at: int = _job["at"]
	var end := mini(at + CHUNK, nodes.size())
	if end > at:
		_classify(at, end, planet_km)
		_job["at"] = end
	if end >= nodes.size():
		_finish(planet_km)


# The lattice nodes of a level in a disc round the centre: rows of latitude spaced by the
# angular spacing, each row's nodes spaced the same along the parallel, every node jittered by its
# own hash so the lattice reads as scatter and never as a grid.
func _make_nodes(planet_km: float) -> void:
	var level: int = _job["level"]
	var center: Vector3 = _job["center"]
	var rho: float = _job["rho"]
	var s := S0_KM * pow(STEP, level) / planet_km
	var lat_c := asin(clampf(center.y, -1.0, 1.0))
	var lon_c := atan2(center.z, center.x)
	var out := PackedVector3Array()
	var i0 := int(floor((lat_c - rho) / s))
	var i1 := int(ceil((lat_c + rho) / s))
	for i in range(i0, i1 + 1):
		var lat := (float(i) + 0.5) * s
		if absf(lat) > deg_to_rad(86.0):
			continue
		var cl := cos(lat)
		var n := maxi(int(round(TAU * cl / s)), 1)
		var dlon := TAU / float(n)
		var span := rho / maxf(cl, 0.05)
		var j0 := int(floor((lon_c - span) / dlon))
		var j1 := int(ceil((lon_c + span) / dlon))
		if j1 - j0 > n:
			j0 = 0
			j1 = n - 1
		for j in range(j0, j1 + 1):
			var h := _hash(level, i, posmod(j, n))
			var lat_n := lat + ((float(h & 0xFF) / 255.0) - 0.5) * 0.9 * s
			var lon_n := (float(j) + ((float((h >> 8) & 0xFF) / 255.0) - 0.5) * 0.9 + 0.5) * dlon
			var cn := cos(lat_n)
			var dir := Vector3(cn * cos(lon_n), sin(lat_n), cn * sin(lon_n))
			if dir.angle_to(center) <= rho:
				out.append(dir)
				if out.size() >= MAX_NODES:
					_job["nodes"] = out
					return
	_job["nodes"] = out


static func _hash(a: int, b: int, c: int) -> int:
	var x := (a * 73856093) ^ (b * 19349663) ^ (c * 83492791)
	x = ((x ^ (x >> 13)) * 1274126177) & 0xFFFFFFFF
	x = (x ^ (x >> 16)) & 0xFFFFFFFF
	return (x * 2246822519) & 0xFFFFFFFF


# Settlements keep room around their symbols: a grid of the places on the tangent plane at the centre.
func _avoid_buckets(planet_km: float, f) -> Dictionary:
	var level: int = _job["level"]
	var spacing := S0_KM * pow(STEP, level)
	var bucket := spacing * 1.5
	var rho_km: float = float(_job["rho"]) * planet_km
	var grid := {}
	var center: Vector3 = _job["center"]
	for g: Dictionary in main.groups():
		var dir: Vector3 = g["direction"]
		if dir.angle_to(center) > float(_job["rho"]) + 0.02:
			continue
		var cell := MapSymbols.cell_of(g)
		var clear := (0.5 * float(MapSymbols.SIZE[cell]) * PER_SCREEN + 0.55) * spacing
		var p: Vector2 = f.to_km(dir, planet_km)
		var key := Vector2i(int(floor(p.x / bucket)), int(floor(p.y / bucket)))
		if not grid.has(key):
			grid[key] = []
		(grid[key] as Array).append(Vector3(p.x, p.y, clear))
	return {"grid": grid, "bucket": bucket}


func _classify(from: int, to: int, planet_km: float) -> void:
	var nodes: PackedVector3Array = _job["nodes"]
	var dirs := nodes.slice(from, to)
	var samples: Dictionary = main.sim.map_samples(dirs, true)
	var cells: PackedInt32Array = samples.get("cells", PackedInt32Array())
	var heights: PackedFloat32Array = samples.get("height_m", PackedFloat32Array())
	if cells.size() != dirs.size():
		return
	var level: int = _job["level"]
	var spacing := S0_KM * pow(STEP, level)
	var f = _job["frame"]
	var avoid: Dictionary = _job["avoid"]
	var grid: Dictionary = avoid["grid"]
	var bucket: float = avoid["bucket"]
	var out: Array = _job.get("out", [])
	for i in dirs.size():
		var dir := dirs[i]
		var h: float = heights[i]
		var cell_id := cells[i]
		var info: Array = _cell_info(cell_id)
		if info.is_empty():
			continue
		var hh := _hash(level, from + i, 7)
		var r1 := float(hh & 0xFFFF) / 65535.0
		var r2 := float((hh >> 16) & 0xFFFF) / 65535.0
		var pick := _pick(info, h, r1, r2, cell_id)
		if pick.x < 0.0:
			continue
		# Keep clear of the settlements' symbols and of rivers.
		var p: Vector2 = f.to_km(dir, planet_km)
		var kx := int(floor(p.x / bucket))
		var ky := int(floor(p.y / bucket))
		var blocked := false
		for dx in range(-1, 2):
			for dy in range(-1, 2):
				var list: Array = grid.get(Vector2i(kx + dx, ky + dy), [])
				for e: Vector3 in list:
					if Vector2(e.x, e.y).distance_to(p) < e.z:
						blocked = true
		if blocked:
			continue
		if pick.x < 10.0 and main.sim.river_clearance(dir) < 0.34 * spacing:
			continue
		out.append([dir, h, pick.x, pick.y, (hh >> 8) & 1])
	_job["out"] = out


# What stands on a point: [glyph, size scale], or glyph -1.
func _pick(info: Array, h: float, r1: float, r2: float, cell_id: int) -> Vector2:
	var biome := int(info[0])
	var elev: float = info[1]
	var temp: float = info[2]
	var rain: float = info[3]
	var ice: float = info[4]
	if h < -30.0:
		return Vector2(G.WAVES, 0.75 + 0.25 * r2) if r1 < 0.035 else Vector2(-1, 0)
	if h < 0.0:
		return Vector2(-1, 0)
	var used := _used.has(cell_id)
	if h >= 1350.0 or elev >= 1500.0:
		if r1 < 0.4:
			var snow := ice > 0.3 or temp - 6.5e-3 * maxf(h - elev, 0.0) < -3.0
			return Vector2(G.SNOW_PEAK if snow else G.PEAK, 0.85 + 0.55 * clampf((maxf(h, elev) - 1350.0) / 2600.0, 0.0, 1.0))
		return Vector2(-1, 0)
	if h >= 520.0 and elev >= 380.0 and biome != 10 and biome != 6:
		return Vector2(G.HILLS, 0.9 + 0.25 * r2) if r1 < 0.2 else Vector2(-1, 0)
	if h < 10.0 and rain > 650.0 and biome in [7, 8, 11, 12, 13, 14] and r2 < 0.55 and r1 < 0.6:
		return Vector2(G.MARSH, 0.9 + 0.2 * r1)
	match biome:
		4, 9:
			return _tree(G.CONIFER, biome, r1, r2, used)
		8, 13:
			return _tree(G.BROADLEAF, biome, r1, r2, used)
		14:
			var t := _tree(G.BROADLEAF, biome, r1, r2, used)
			if t.x >= 0.0 and r2 > 0.62:
				t.x = G.PALM
			return t
		11:
			return Vector2(G.SHRUB, 0.8 + 0.4 * r2) if r1 < 0.26 else Vector2(-1, 0)
		12:
			if r1 < 0.2:
				return Vector2(G.ACACIA, 0.8 + 0.4 * r2)
			return Vector2(G.TUFTS, 0.9) if r1 < 0.36 else Vector2(-1, 0)
		7:
			return Vector2(G.TUFTS, 0.8 + 0.4 * r2) if r1 < (0.1 if used else 0.2) else Vector2(-1, 0)
		3:
			return Vector2(G.TUFTS, 0.7 + 0.3 * r2) if r1 < 0.16 else Vector2(-1, 0)
		10:
			return Vector2(G.DUNES, 0.9 + 0.3 * r2) if r1 < 0.5 else Vector2(-1, 0)
		6:
			return Vector2(G.DUNES, 0.85 + 0.25 * r2) if r1 < 0.28 else Vector2(-1, 0)
		5:
			return Vector2(G.TUFTS, 0.7) if r1 < 0.08 else Vector2(-1, 0)
	return Vector2(-1, 0)


# A forest's glyphs follow the 3D forest's own tree density, thinned where a people works the land.
func _tree(glyph: int, biome: int, r1: float, r2: float, used: bool) -> Vector2:
	var p := clampf(float(TREES.get(biome, 0.5)) * 0.8, 0.0, 0.92) * (0.4 if used else 1.0)
	return Vector2(glyph, 0.85 + 0.3 * r2) if r1 < p else Vector2(-1, 0)


func _cell_info(cell: int) -> Array:
	var c = _cells.get(cell)
	if c != null:
		return c
	var info: Dictionary = main.sim.cell_info(cell)
	if info.is_empty():
		return []
	c = [int(info.get("biome", 0)), float(info.get("elevation_m", 0.0)), float(info.get("annual_temperature_c", 10.0)),
		float(info.get("annual_precipitation_mm", 500.0)), float(info.get("ice", 0.0))]
	_cells[cell] = c
	return c


# The finished level becomes a layer: a MultiMesh of the glyphs on a fresh material, swapped in whole.
func _finish(planet_km: float) -> void:
	var level: int = _job["level"]
	var out: Array = _job.get("out", [])
	var spacing_r := S0_KM * pow(STEP, level) / planet_km
	var n := out.size()
	var buf := PackedFloat32Array()
	buf.resize(n * 20)
	for i in n:
		var e: Array = out[i]
		var dir: Vector3 = e[0]
		var o := i * 20
		buf[o] = 1.0
		buf[o + 5] = 1.0
		buf[o + 10] = 1.0
		buf[o + 3] = dir.x
		buf[o + 7] = dir.y
		buf[o + 11] = dir.z
		buf[o + 12] = dir.x   # the up vector, for the shader's lift
		buf[o + 13] = dir.y
		buf[o + 14] = dir.z
		buf[o + 15] = 1.0
		var glyph: int = int(e[2])
		buf[o + 16] = spacing_r * float(SIZE_MUL[glyph]) * float(e[3])
		buf[o + 17] = float(glyph)
		buf[o + 18] = float(e[1])
		buf[o + 19] = float(e[4])
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.use_custom_data = true
	mm.mesh = _quad
	mm.instance_count = n
	if n > 0:
		mm.buffer = buf
	var l: Dictionary = _layers.get(level, {})
	if l.is_empty():
		var inst := MultiMeshInstance3D.new()
		inst.name = "Glyphs%d" % level
		inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
		var mat := _make_material(planet_km)
		inst.material_override = mat
		add_child(inst)
		l = {"inst": inst, "mat": mat}
		_layers[level] = l
	(l["inst"] as MultiMeshInstance3D).multimesh = mm
	l["center"] = _job["center"]
	l["rho"] = _job["rho"]
	l["count"] = n
	builds += 1
	_job.clear()


func _make_material(planet_km: float) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/map_glyph.gdshader")
	mat.set_shader_parameter("glyph_atlas", _atlas)
	mat.set_shader_parameter("pal_ink", PackedVector3Array(INK))
	mat.set_shader_parameter("pal_lit", PackedVector3Array(LIT))
	mat.set_shader_parameter("pal_shade", PackedVector3Array(SHADE))
	var opacity := PackedVector2Array()
	for i in OPACITY.size():
		opacity.append(Vector2(float(OPACITY[i]), float(HALO[i])))
	mat.set_shader_parameter("pal_opacity", opacity)
	mat.set_shader_parameter("radius_m", planet_km * 1000.0)
	mat.set_shader_parameter("near_radii", NEAR_RADII)
	mat.set_shader_parameter("sun_dir", _sun[0])
	mat.set_shader_parameter("day_night", _sun[1])
	mat.set_shader_parameter("night_level", _sun[2])
	return mat


# The tangent plane at a point (north up the screen, as RegionView.frame_at makes it), for distances in km.
class RegionViewFrame extends RefCounted:
	var up: Vector3
	var north: Vector3
	var east: Vector3

	func _init(at: Vector3) -> void:
		var f := RegionView.frame_at(at)
		up = f[0]
		north = f[1]
		east = f[2]

	func to_km(dir: Vector3, planet_km: float) -> Vector2:
		return Vector2(dir.dot(east), dir.dot(north)) * planet_km


func layer_counts() -> Array:
	var out := []
	for level in _layers.keys():
		out.append([level, _layers[level]["count"], (_layers[level]["inst"] as Node3D).visible])
	return out
