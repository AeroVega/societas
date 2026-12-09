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


# A river's centre line (directions on the surface) and its half width in km.
func add_course(dirs: PackedVector3Array, half_km: float, reach := 0) -> void:
	var prev := Vector2.ZERO
	for k in dirs.size():
		var p := local_of(dirs[k])
		if k > 0:
			_add_segment(prev, p, half_km)
			_style.append(Vector3(reach, float(k - 1) / (dirs.size() - 1), 1.0 / (dirs.size() - 1)))
		prev = p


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
# to the point (a unit vector), the river's middle there, its half width]. The distance is
# FAR when no river is within REACH_KM.
func nearest(p: Vector2) -> Array:
	var list: PackedInt32Array = _cells.get(Vector2i(int(floor(p.x / CELL_KM)), int(floor(p.y / CELL_KM))), PackedInt32Array())
	var best := FAR
	var away := Vector2.ZERO
	var middle := p
	var half := 0.0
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
			away = (p - q).normalized() if p.distance_to(q) > 1e-6 else (b - a).orthogonal().normalized()
	return [best, away, middle, half]


func clearance(p: Vector2) -> float:
	return nearest(p)[0]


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
# Each grid texel holds the offset and count of the segments near that cell.
func upload_to(material: ShaderMaterial) -> void:
	material.set_shader_parameter("rivers_on", not is_empty())
	if is_empty():
		return
	var cells := _cells.keys()
	var low: Vector2i = cells[0]
	var high: Vector2i = low
	for cell: Vector2i in cells:
		low = low.min(cell)
		high = high.max(cell)
	var size := high - low + Vector2i.ONE
	var grid := PackedFloat32Array()
	grid.resize(size.x * size.y * 2)
	var data := PackedFloat32Array()
	for i in _style.size():
		var o := i * 5
		data.append_array([_seg[o], _seg[o + 1], _seg[o + 2], _seg[o + 3],
			_seg[o + 4], _style[i].x, _style[i].y, _style[i].z])
	for cell: Vector2i in cells:
		var local := cell - low
		var at := (local.y * size.x + local.x) * 2
		var indices: PackedInt32Array = _cells[cell]
		grid[at] = float(data.size() / 4)
		grid[at + 1] = float(indices.size())
		for index in indices:
			data.append_array([float(index * 2), 0.0, 0.0, 0.0])
	var rows := ceili(float(data.size()) / (DATA_WIDTH * 4))
	data.resize(rows * DATA_WIDTH * 4)
	material.set_shader_parameter("river_grid", ImageTexture.create_from_image(
		Image.create_from_data(size.x, size.y, false, Image.FORMAT_RGF, grid.to_byte_array())))
	material.set_shader_parameter("river_segments", ImageTexture.create_from_image(
		Image.create_from_data(DATA_WIDTH, rows, false, Image.FORMAT_RGBAF, data.to_byte_array())))
	material.set_shader_parameter("river_grid_origin", low)
	material.set_shader_parameter("river_cell_km", CELL_KM)
	material.set_shader_parameter("river_up", _up)
	material.set_shader_parameter("river_east", _east)
	material.set_shader_parameter("river_north", _north)
