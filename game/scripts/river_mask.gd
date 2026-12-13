# Sprint 14: where the drawn rivers run, as flat km about the known land's
# centre, so what stands on the land (trees, stones, villages, fields) keeps
# off the water. Decoration only: the mask is read from the courses the
# society view draws (SocietyView._build_courses) and never feeds the
# simulation. Built once for a set of courses and not changed afterwards, so
# the scenery's worker threads may read it.
#
# A river is a list of segments with a half width. A query finds the
# distance to the nearest bank (negative on the water) among the segments in
# its own cell of a coarse grid; segments are entered in every cell they come
# within REACH_KM of, so a query far from any river answers FAR.
class_name RiverMask
extends RefCounted

const CELL_KM := 12.0
const SHADER_CELL_KM := 6.0   # tighter shader lookup grid (bounded <= 1024 texels per side)
const REACH_KM := 4.0         # farther than this from a bank, the answer is FAR
const FAR := 1.0e9
const DATA_WIDTH := 512

var serial := 0               # names this mask: scenery and places lay out again when it changes
var _up := Vector3.UP
var _north := Vector3.FORWARD
var _east := Vector3.RIGHT
var _planet_km := 6371.0
var _seg := PackedFloat32Array()   # ax, ay, bx, by, half width: five floats a segment
var _style := PackedVector3Array() # reach index, progress and span for each segment
var _cells := {}                   # Vector2i -> PackedInt32Array of segment indexes
var _gpu_grid: ImageTexture = null
var _gpu_segs: ImageTexture = null
var _gpu_origin := Vector2i.ZERO
var _gpu_cell_km := CELL_KM


func setup(centre: Vector3, planet_km: float, new_serial: int) -> void:
	# The same frame as RegionView.frame_at (not called, so the mask needs no other script).
	_up = centre.normalized()
	var north := Vector3.UP - _up * _up.dot(Vector3.UP)
	_north = (north if north.length() >= 1e-5 else Vector3.FORWARD).normalized()
	_east = _north.cross(_up)
	_planet_km = planet_km
	serial = new_serial


func is_empty() -> bool:
	return _seg.is_empty()


# A direction on the planet to km east and north of the centre.
func local_of(dir: Vector3) -> Vector2:
	var d := dir.normalized()
	var t := Vector2(d.dot(_east), d.dot(_north))
	var s := t.length()
	if s < 1e-9:
		return Vector2.ZERO
	return t / s * atan2(s, d.dot(_up)) * _planet_km   # (atan2: acos of a near-1 cosine loses the small angles)


# The reverse: a point in local km to a direction.
func dir_of(p: Vector2) -> Vector3:
	var r := p.length()
	if r < 1e-6:
		return _up
	var a := r / _planet_km
	return (_up * cos(a) + (_east * p.x + _north * p.y) * (sin(a) / r)).normalized()


# Trace a reach in the same local kilometres used by the rendered water.
# The end slopes carry the channel through shared nodes, and the meander
# fades to zero at both ends so it cannot break or kink a confluence.
static func meander(a: Vector2, b: Vector2, start: Vector2, finish: Vector2,
		half_km: float, phase: float, grade_m_per_km: float) -> PackedVector2Array:
	var axis := b - a
	var length := axis.length()
	if length < 0.001:
		return PackedVector2Array([a, b])
	var forward := axis / length
	var side := forward.orthogonal()
	var s0 := _course_slope(start, forward, side)
	var s1 := _course_slope(finish, forward, side)
	var amplitude := minf(length * 0.15, 6.5)
	amplitude *= lerpf(0.45, 1.0, 1.0 - smoothstep(1.0, 14.0, grade_m_per_km))
	amplitude *= 0.83 + 0.17 * sin(phase * 0.73)
	var cycles := clampf(length / 53.0 + 0.32 * sin(phase * 1.58), 0.65, 1.9)
	var error := maxf(0.055, half_km * 0.12)
	var out := PackedVector2Array([a])
	# Start with quarter intervals so inflections cannot hide between samples.
	for i in 4:
		var t0 := float(i) / 4.0
		var t1 := float(i + 1) / 4.0
		var p1 := b if i == 3 else _course_point(a, axis, side, t1, s0, s1, amplitude, cycles, phase)
		var p0 := out[-1]
		var q1 := _course_point(a, axis, side, t0 + 0.0625, s0, s1, amplitude, cycles, phase)
		var mid := _course_point(a, axis, side, t0 + 0.125, s0, s1, amplitude, cycles, phase)
		var q3 := _course_point(a, axis, side, t0 + 0.1875, s0, s1, amplitude, cycles, phase)
		if maxf(q1.distance_to(p0.lerp(mid, 0.5)), q3.distance_to(mid.lerp(p1, 0.5))) > error:
			out.append_array(PackedVector2Array([q1, mid, q3]))
		elif maxf(mid.distance_to(p0.lerp(p1, 0.5)),
				maxf(q1.distance_to(p0.lerp(p1, 0.25)), q3.distance_to(p0.lerp(p1, 0.75)))) > error:
			out.append(mid)
		out.append(p1)
	return out


static func _course_slope(direction: Vector2, forward: Vector2, side: Vector2) -> float:
	return clampf(direction.dot(side) / maxf(0.45, direction.dot(forward)), -0.85, 0.85)


static func _course_point(a: Vector2, axis: Vector2, side: Vector2, t: float,
		s0: float, s1: float, amplitude: float, cycles: float, phase: float) -> Vector2:
	var u := 1.0 - t
	var join := axis.length() * t * u * (s0 * u - s1 * t)
	var envelope := sin(PI * t)
	var bends := sin(TAU * cycles * t + phase) + 0.22 * sin(TAU * (cycles + 1.0) * t - phase)
	return a + axis * t + side * (join + amplitude * envelope * envelope * bends)


# A river's centre line (directions on the surface) and its half width in km.
func add_course(dirs: PackedVector3Array, half_km: float, reach := 0) -> void:
	var points := PackedVector2Array()
	var length := 0.0
	for direction in dirs:
		var point := local_of(direction)
		if not points.is_empty():
			length += points[-1].distance_to(point)
		points.append(point)
	if length < 0.001:
		return
	var distance := 0.0
	for k in points.size() - 1:
		var span := points[k].distance_to(points[k + 1])
		if span <= 0.00001:
			continue
		_add_segment(points[k], points[k + 1], half_km)
		_style.append(Vector3(reach, distance / length, span / length))
		distance += span


func _add_segment(a: Vector2, b: Vector2, half_km: float) -> void:
	var at := _seg.size() / 5
	_seg.append_array([a.x, a.y, b.x, b.y, half_km])
	var pad := half_km + REACH_KM
	var i0 := int(floor((minf(a.x, b.x) - pad) / CELL_KM))
	var i1 := int(floor((maxf(a.x, b.x) + pad) / CELL_KM))
	var j0 := int(floor((minf(a.y, b.y) - pad) / CELL_KM))
	var j1 := int(floor((maxf(a.y, b.y) + pad) / CELL_KM))
	for i in range(i0, i1 + 1):
		for j in range(j0, j1 + 1):
			var key := Vector2i(i, j)
			var list: PackedInt32Array = _cells.get(key, PackedInt32Array())
			list.append(at)
			_cells[key] = list


# The nearest bank: [distance in km (negative on the water), the way from the river's middle
# to the point (a unit vector), the river's middle there, its half width, reach index]. The distance is
# FAR when no river is within REACH_KM.
func nearest(p: Vector2) -> Array:
	var list: PackedInt32Array = _cells.get(Vector2i(int(floor(p.x / CELL_KM)), int(floor(p.y / CELL_KM))), PackedInt32Array())
	var best := FAR
	var away := Vector2.ZERO
	var middle := p
	var half := 0.0
	var reach := -1
	for idx in list:
		var o := idx * 5
		var a := Vector2(_seg[o], _seg[o + 1])
		var b := Vector2(_seg[o + 2], _seg[o + 3])
		var q := Geometry2D.get_closest_point_to_segment(p, a, b)
		var d := p.distance_to(q) - _seg[o + 4]
		if d < best:
			best = d
			middle = q
			half = _seg[o + 4]
			reach = int(_style[idx].x)
			away = (p - q).normalized() if p.distance_to(q) > 1e-6 else (b - a).orthogonal().normalized()
	return [best, away, middle, half, reach]


func clearance(p: Vector2) -> float:
	return nearest(p)[0]


# Test an oriented footprint against the same water capsules the shader draws.
func covers_footprint(corners: PackedVector2Array, margin: float) -> bool:
	var centre := (corners[0] + corners[2]) * 0.5
	var reach := maxf(centre.distance_to(corners[0]), centre.distance_to(corners[1])) + margin
	var gap := clearance(centre)
	if gap <= margin:
		return true
	if reach <= REACH_KM and gap > reach:
		return false
	var lo := corners[0]
	var hi := lo
	for p in corners:
		lo = lo.min(p)
		hi = hi.max(p)
	var first := Vector2i((lo / CELL_KM).floor())
	var last := Vector2i((hi / CELL_KM).floor())
	var seen := {}
	for x in range(first.x, last.x + 1):
		for y in range(first.y, last.y + 1):
			for idx in _cells.get(Vector2i(x, y), PackedInt32Array()):
				if seen.has(idx):
					continue
				seen[idx] = true
				var i: int = idx * 5
				var a := Vector2(_seg[i], _seg[i + 1])
				var b := Vector2(_seg[i + 2], _seg[i + 3])
				var width := _seg[i + 4] + margin
				if Geometry2D.is_point_in_polygon(a, corners) or Geometry2D.is_point_in_polygon(b, corners):
					return true
				for k in corners.size():
					var ends := Geometry2D.get_closest_points_between_segments(a, b, corners[k], corners[(k + 1) % corners.size()])
					if ends[0].distance_squared_to(ends[1]) <= width * width:
						return true
	return false


# Where a point near a river could stand on either bank, clear of it by `margin_km`: the point
# itself when it is clear already, else one place on each bank, the nearer first.
func banks(p: Vector2, margin_km: float) -> Array:
	var n := nearest(p)
	if (n[0] as float) >= margin_km:
		return [p]
	var out: Array = []
	for side in [1.0, -1.0]:
		out.append(pushed((n[2] as Vector2) + (n[1] as Vector2) * side * ((n[3] as float) + margin_km + 0.05), margin_km))
	out.sort_custom(func(a, b): return p.distance_to(a) < p.distance_to(b))
	return out


# Moves a point out of the river (and its banks' margin) the shortest way, so it clears the
# nearest bank by `margin_km`. A few steps settle it where two rivers meet.
func pushed(p: Vector2, margin_km: float) -> Vector2:
	var at := p
	for step in 4:
		var n := nearest(at)
		var c: float = n[0]
		if c >= margin_km:
			break
		at += (n[1] as Vector2) * (margin_km - c + 0.05)
	return at


# The regional terrain shader reads the same capsule union as clearance().
# Uses a tighter 4 km cell grid padded to exact shader reach (water + bank + AA)
# and caches the GPU textures across materials.
func upload_to(material: ShaderMaterial) -> void:
	material.set_shader_parameter("rivers_on", not is_empty())
	if is_empty():
		return
	if _gpu_grid == null:
		var seg_count := _style.size()
		var min_x := INF
		var min_y := INF
		var max_x := -INF
		var max_y := -INF
		for i in seg_count:
			var o := i * 5
			var pad := _seg[o + 4] * 1.6 + 0.9
			min_x = minf(min_x, minf(_seg[o], _seg[o + 2]) - pad)
			max_x = maxf(max_x, maxf(_seg[o], _seg[o + 2]) + pad)
			min_y = minf(min_y, minf(_seg[o + 1], _seg[o + 3]) - pad)
			max_y = maxf(max_y, maxf(_seg[o + 1], _seg[o + 3]) + pad)
		var cell_km := clampf(maxf(max_x - min_x, max_y - min_y) / 1024.0, SHADER_CELL_KM, CELL_KM)
		var scells := {}
		for i in seg_count:
			var o := i * 5
			var ax := _seg[o]
			var ay := _seg[o + 1]
			var bx := _seg[o + 2]
			var by := _seg[o + 3]
			var half_km := _seg[o + 4]
			# Exact shader reach: half_km + bank_w (0.2 + 0.6 * half_km) + max AA (0.46) + safety margin.
			var pad := half_km * 1.6 + 0.9
			var i0 := int(floor((minf(ax, bx) - pad) / cell_km))
			var i1 := int(floor((maxf(ax, bx) + pad) / cell_km))
			var j0 := int(floor((minf(ay, by) - pad) / cell_km))
			var j1 := int(floor((maxf(ay, by) + pad) / cell_km))
			for cx in range(i0, i1 + 1):
				for cy in range(j0, j1 + 1):
					var k := Vector2i(cx, cy)
					var list: PackedInt32Array = scells.get(k, PackedInt32Array())
					list.append(i)
					scells[k] = list
		var cells := scells.keys()
		var low: Vector2i = cells[0]
		var high: Vector2i = low
		for cell: Vector2i in cells:
			low = low.min(cell)
			high = high.max(cell)
		var size := high - low + Vector2i.ONE
		var grid := PackedFloat32Array()
		grid.resize(size.x * size.y * 2)
		var data := PackedFloat32Array()
		for i in seg_count:
			var o := i * 5
			data.append_array([_seg[o], _seg[o + 1], _seg[o + 2], _seg[o + 3],
				_seg[o + 4], _style[i].x, _style[i].y, _style[i].z])
		for cell: Vector2i in cells:
			var local := cell - low
			var at := (local.y * size.x + local.x) * 2
			var indices: PackedInt32Array = scells[cell]
			grid[at] = float(data.size() / 4)
			grid[at + 1] = float(indices.size())
			for index in indices:
				data.append_array([float(index * 2), 0.0, 0.0, 0.0])
		var rows := ceili(float(data.size()) / (DATA_WIDTH * 4))
		data.resize(rows * DATA_WIDTH * 4)
		_gpu_grid = ImageTexture.create_from_image(
			Image.create_from_data(size.x, size.y, false, Image.FORMAT_RGF, grid.to_byte_array()))
		_gpu_segs = ImageTexture.create_from_image(
			Image.create_from_data(DATA_WIDTH, rows, false, Image.FORMAT_RGBAF, data.to_byte_array()))
		_gpu_origin = low
		_gpu_cell_km = cell_km
	material.set_shader_parameter("river_grid", _gpu_grid)
	material.set_shader_parameter("river_segments", _gpu_segs)
	material.set_shader_parameter("river_grid_origin", _gpu_origin)
	material.set_shader_parameter("river_cell_km", _gpu_cell_km)
	material.set_shader_parameter("river_up", _up)
	material.set_shader_parameter("river_east", _east)
	material.set_shader_parameter("river_north", _north)
