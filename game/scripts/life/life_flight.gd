# A flight of the age of life's camera, laid out before it is flown: over the real ground, with
# the heading that follows the way it goes, a lean into its turns, and the land's heights read
# ahead so that it clears what stands in its way.
#
# It is given as keys in time: the place looked at, how far off, how steeply down (degrees above
# the horizon the eye looks from: 90 straight down) and how far to the side of the way it goes.
# Everything between is worked out here once, HZ times a second, and `pose` reads it back. The
# directions are kept in doubles (CameraRig: a float32 point is good to 0.4 m, and the forest is
# flown over at 200).
class_name LifeFlight
extends RefCounted

const HZ := 30.0             # samples a second (a flight high round the planet does with fewer)
const TURN_S := 0.45         # how softly the heading follows the way (seconds, the width of the smoothing)
const LEAN := 0.55           # the roll for each radian a second of turning
const LEAN_MAX := 0.24
const CLEAR_S := 1.1         # the land is cleared this long before and after it is under the eye
const CLEAR_SHARE := 0.30    # and by this share of the camera's own distance

var seconds := 0.0
var hz := HZ
var _at := PackedFloat64Array()        # three to a sample
var _dist := PackedFloat64Array()
var _tilt := PackedFloat64Array()
var _heading := PackedFloat64Array()
var _roll := PackedFloat64Array()
var _stand := PackedFloat64Array()     # the radius the point looked at stands at


# A key: {"t": seconds, "at": Vector3 or PackedFloat64Array, "dist": radii, "tilt": degrees,
# "look": degrees to the right of the way it goes (0)}.
# `from` is the pose it starts from ({at, dist, heading, tilt, roll, way: radians a second in 3D}).
func lay(main: Node, keys: Array, from: Dictionary, rate := HZ) -> LifeFlight:
	hz = rate
	seconds = float(keys[-1]["t"])
	var n := maxi(int(ceil(seconds * hz)) + 1, 2)
	_at.resize(n * 3)
	for a: PackedFloat64Array in [_dist, _tilt, _heading, _roll, _stand]:
		a.resize(n)
	var ts := PackedFloat64Array()
	var looks := PackedFloat64Array()
	var points := []
	for k in keys:
		ts.append(float(k["t"]))
		looks.append(deg_to_rad(float(k.get("look", 0.0))))
		points.append(k["at"] if k["at"] is PackedFloat64Array else CameraRig._dnorm(CameraRig._dvec(k["at"])))
	var way0: PackedFloat64Array = from.get("way", PackedFloat64Array([0.0, 0.0, 0.0]))
	var tangents := _tangents(ts, points, way0)
	var ld := PackedFloat64Array()
	var tl := PackedFloat64Array()
	for k in keys:
		ld.append(log(float(k["dist"])))
		tl.append(deg_to_rad(float(k["tilt"])))
	var ld_m := _slopes(ts, ld)
	var tl_m := _slopes(ts, tl)
	var lk_m := _slopes(ts, looks)
	ld_m[0] = float(from.get("ld_rate", 0.0))
	tl_m[0] = float(from.get("tilt_rate", 0.0))
	var look := PackedFloat64Array()
	look.resize(n)
	var k := 0
	for i in n:
		var t := minf(float(i) / hz, seconds)
		while k < ts.size() - 2 and t > ts[k + 1]:
			k += 1
		var span := ts[k + 1] - ts[k]
		var u := clampf((t - ts[k]) / span, 0.0, 1.0)
		var a: PackedFloat64Array = points[k]
		var b: PackedFloat64Array = points[k + 1]
		var ma: PackedFloat64Array = tangents[k]
		var mb: PackedFloat64Array = tangents[k + 1]
		var p := PackedFloat64Array([0.0, 0.0, 0.0])
		for c in 3:
			p[c] = _hermite(a[c], b[c], ma[c] * span, mb[c] * span, u)
		p = CameraRig._dnorm(p)
		_at[i * 3] = p[0]
		_at[i * 3 + 1] = p[1]
		_at[i * 3 + 2] = p[2]
		_dist[i] = clampf(exp(_hermite(ld[k], ld[k + 1], ld_m[k] * span, ld_m[k + 1] * span, u)), CameraRig.MIN_DIST, CameraRig.MAX_DIST)
		_tilt[i] = clampf(_hermite(tl[k], tl[k + 1], tl_m[k] * span, tl_m[k + 1] * span, u), 0.02, PI * 0.5)
		look[i] = _hermite(looks[k], looks[k + 1], lk_m[k] * span, lk_m[k + 1] * span, u)
	_head(from, look)
	_clear_ground(main)
	return self


static func _hermite(a: float, b: float, ma: float, mb: float, u: float) -> float:
	var u2 := u * u
	var u3 := u2 * u
	return a * (2.0 * u3 - 3.0 * u2 + 1.0) + ma * (u3 - 2.0 * u2 + u) + b * (3.0 * u2 - 2.0 * u3) + mb * (u3 - u2)


# Slopes that never overshoot a key (Fritsch and Carlson): the camera does not dip below the height
# it was asked for on its way to the next.
static func _slopes(ts: PackedFloat64Array, v: PackedFloat64Array) -> PackedFloat64Array:
	var n := v.size()
	var m := PackedFloat64Array()
	m.resize(n)
	for i in range(1, n - 1):
		var h0 := ts[i] - ts[i - 1]
		var h1 := ts[i + 1] - ts[i]
		var d0 := (v[i] - v[i - 1]) / h0
		var d1 := (v[i + 1] - v[i]) / h1
		if d0 * d1 <= 0.0:
			m[i] = 0.0
		else:
			var w0 := 2.0 * h1 + h0
			var w1 := h1 + 2.0 * h0
			m[i] = (w0 + w1) / (w0 / d0 + w1 / d1)
	return m


# How the place looked at moves through each key: the mean of the ways in and out, weighed by time.
# It starts as it was already moving, and ends at rest.
static func _tangents(ts: PackedFloat64Array, points: Array, way0: PackedFloat64Array) -> Array:
	var out := []
	for i in points.size():
		var m := PackedFloat64Array([0.0, 0.0, 0.0])
		if i == 0:
			m = way0
		elif i < points.size() - 1:
			var h0 := ts[i] - ts[i - 1]
			var h1 := ts[i + 1] - ts[i]
			var a: PackedFloat64Array = points[i - 1]
			var b: PackedFloat64Array = points[i]
			var c: PackedFloat64Array = points[i + 1]
			var v0 := PackedFloat64Array([(b[0] - a[0]) / h0, (b[1] - a[1]) / h0, (b[2] - a[2]) / h0])
			var v1 := PackedFloat64Array([(c[0] - b[0]) / h1, (c[1] - b[1]) / h1, (c[2] - b[2]) / h1])
			# A quick leg into a slow one: the slow one's pace at the key, so it is not overshot.
			var s0 := CameraRig._dlen(v0)
			var s1 := CameraRig._dlen(v1)
			var pace := 2.0 * s0 * s1 / maxf(s0 + s1, 1e-12)
			var way := PackedFloat64Array([v0[0] * h1 + v1[0] * h0, v0[1] * h1 + v1[1] * h0, v0[2] * h1 + v1[2] * h0])
			var l := CameraRig._dlen(way)
			if l > 1e-12:
				m = CameraRig._dscale(way, pace / l)
		out.append(m)
	return out


# The heading: along the way it goes, turned by the look; softened, and joined to the heading the
# camera had. The lean follows how fast it turns, and only as far as it looks ahead, not down.
func _head(from: Dictionary, look: PackedFloat64Array) -> void:
	var n := _dist.size()
	var raw := PackedFloat64Array()
	raw.resize(n)
	var known := -1
	var last: float = from.get("heading", 0.0)
	for i in n:
		var j := mini(i + 1, n - 1)
		var h := maxi(i - 1, 0)
		var px := _at[i * 3]
		var py := _at[i * 3 + 1]
		var pz := _at[i * 3 + 2]
		var vx := _at[j * 3] - _at[h * 3]
		var vy := _at[j * 3 + 1] - _at[h * 3 + 1]
		var vz := _at[j * 3 + 2] - _at[h * 3 + 2]
		# East and north at the place (RegionView.frame_at's axes).
		var ex := pz
		var ez := -px
		var el := maxf(sqrt(ex * ex + ez * ez), 1e-9)
		ex /= el
		ez /= el
		var east := vx * ex + vz * ez
		var north := (vy - py * (vx * px + vy * py + vz * pz)) / maxf(sqrt(maxf(1.0 - py * py, 1e-9)), 1e-6)
		var pace := sqrt(vx * vx + vy * vy + vz * vz)
		# Hovering, the way means nothing: it keeps the last it had.
		if pace > maxf(_dist[i] * 0.0008, 1e-11):
			var a := atan2(east, north)
			last = last + wrapf(a - last, -PI, PI)
			if known < 0:
				known = i
				for q in i:
					raw[q] = last
		raw[i] = last
	if known < 0:
		raw.fill(last)
	var soft := _smoothed(raw, TURN_S)
	var h0: float = from.get("heading", 0.0)
	var first := h0 + wrapf(soft[0] + look[0] - h0, -PI, PI) - soft[0] - look[0]
	for i in n:
		_heading[i] = soft[i] + look[i] + first
	var off := h0 - _heading[0]
	var ease := minf(2.2, seconds * 0.6)
	for i in n:
		_heading[i] += off * (1.0 - smoothstep(0.0, ease, float(i) / hz))
	var lean := PackedFloat64Array()
	lean.resize(n)
	for i in n:
		var turn := (_heading[mini(i + 3, n - 1)] - _heading[maxi(i - 3, 0)]) * hz / float(mini(i + 3, n - 1) - maxi(i - 3, 0))
		lean[i] = clampf(turn * LEAN, -LEAN_MAX, LEAN_MAX) * pow(cos(_tilt[i]), 1.5)
	lean = _smoothed(lean, 0.5)
	var roll0: float = from.get("roll", 0.0)
	for i in n:
		_roll[i] = lean[i] * smoothstep(0.0, 0.8, seconds - float(i) / hz) + (roll0 - lean[0]) * (1.0 - smoothstep(0.0, 1.2, float(i) / hz))


# A running mean, twice over (close to a bell curve), holding the ends.
func _smoothed(v: PackedFloat64Array, width_s: float) -> PackedFloat64Array:
	var n := v.size()
	var r := maxi(int(width_s * hz * 0.5), 1)
	var out := v
	for pass_ in 2:
		var sums := PackedFloat64Array()
		sums.resize(n + 1)
		for i in n:
			sums[i + 1] = sums[i] + out[i]
		var next := PackedFloat64Array()
		next.resize(n)
		for i in n:
			var w := mini(r, mini(i, n - 1 - i))   # narrower toward the ends, so they stay where they are
			next[i] = (sums[i + w + 1] - sums[i - w]) / float(2 * w + 1)
		out = next
	return out


# The radius the place looked at stands at: the ground itself from far off; close to it, the
# highest the land comes within reach of the eye, smoothed, so that hills pass below.
func _clear_ground(main: Node) -> void:
	var n := _dist.size()
	var dirs := PackedVector3Array()
	dirs.resize(n)
	for i in n:
		dirs[i] = Vector3(_at[i * 3], _at[i * 3 + 1], _at[i * 3 + 2])
	var here := _land(main, dirs)
	var ground := PackedFloat64Array()
	ground.resize(n)
	for i in n:
		ground[i] = here[i] * CameraRig.exaggeration_at(_dist[i])
	# The eye trails the place it looks at; only query under-eye heights where _dist < 0.12.
	var under := PackedVector3Array()
	var under_idx := PackedInt32Array()
	for i in n:
		if _dist[i] < 0.12:
			under_idx.append(i)
			under.append(eye_dir(i))
	var below := _land(main, under) if not under.is_empty() else PackedFloat64Array()
	var need := ground.duplicate()
	for k in under_idx.size():
		var i := under_idx[k]
		var there := below[k] * CameraRig.exaggeration_at(_dist[i])
		# What the camera's own height above the place does not already clear.
		need[i] = maxf(need[i], there + CLEAR_SHARE * _dist[i] * sin(_tilt[i]) - _dist[i] * sin(_tilt[i]))
	var reach := int(CLEAR_S * hz)
	var high := _running_max(need, reach)
	high = _smoothed(high, CLEAR_S * 1.6)
	var level := _smoothed(ground, CLEAR_S)
	for i in n:
		var low := 1.0 - smoothstep(0.05, 0.25, _dist[i])
		_stand[i] = 1.0 + lerpf(level[i], maxf(high[i], ground[i]), low)


# How far the land as drawn close up stands from the planet's sphere, to scale (globe radii). It is
# asked of the land itself: from where a flight is laid out, what it will pass is not drawn yet.
static func _land(main: Node, dirs: PackedVector3Array) -> PackedFloat64Array:
	var p: Dictionary = main.state["params"]
	var m := 1.0 / (float(p["radius_km"]) * 1000.0)
	var heights: PackedFloat32Array = main.sim.drawn_heights(dirs)
	var out := PackedFloat64Array()
	out.resize(dirs.size())
	for i in heights.size():
		out[i] = (float(p["ocean_level_m"]) + maxf(heights[i], 0.0)) * m
	return out


# The highest value within `reach` samples either way.
static func _running_max(v: PackedFloat64Array, reach: int) -> PackedFloat64Array:
	var n := v.size()
	var out := PackedFloat64Array()
	out.resize(n)
	var ring: Array[int] = []
	var head := 0
	var next := 0
	for i in n:
		while next < mini(i + reach + 1, n):
			while ring.size() > head and v[ring[-1]] <= v[next]:
				ring.pop_back()
			ring.append(next)
			next += 1
		while ring[head] < i - reach:
			head += 1
		out[i] = v[ring[head]]
	return out


# --- Flying it ------------------------------------------------------------------------

func _index(t: float) -> int:
	return clampi(int(t * hz), 0, _dist.size() - 2)


static func _mix(v: PackedFloat64Array, i: int, u: float) -> float:
	return v[i] + (v[i + 1] - v[i]) * u


func place(t: float) -> PackedFloat64Array:
	var i := _index(t)
	var u := clampf(t * hz - i, 0.0, 1.0)
	var a := i * 3
	return CameraRig._dnorm(PackedFloat64Array([_at[a] + (_at[a + 3] - _at[a]) * u,
		_at[a + 1] + (_at[a + 4] - _at[a + 1]) * u, _at[a + 2] + (_at[a + 5] - _at[a + 2]) * u]))


func dist_at(t: float) -> float:
	var i := _index(t)
	return _mix(_dist, i, clampf(t * hz - i, 0.0, 1.0))


func heading_at(t: float) -> float:
	var i := _index(t)
	return _mix(_heading, i, clampf(t * hz - i, 0.0, 1.0))


func tilt_at(t: float) -> float:
	var i := _index(t)
	return _mix(_tilt, i, clampf(t * hz - i, 0.0, 1.0))


# How many of its own distances the camera covers a second: what makes a flight feel fast.
func rush(t: float) -> float:
	var i := clampi(int(t * hz), 1, _dist.size() - 2)
	var dx := _at[i * 3 + 3] - _at[i * 3 - 3]
	var dy := _at[i * 3 + 4] - _at[i * 3 - 2]
	var dz := _at[i * 3 + 5] - _at[i * 3 - 1]
	return sqrt(dx * dx + dy * dy + dz * dz) * hz * 0.5 / _dist[i]


# Puts the camera where the flight has it at `t`.
func fly(rig: CameraRig, t: float) -> void:
	var i := _index(t)
	var u := clampf(t * hz - i, 0.0, 1.0)
	rig.drive(place(t), _mix(_stand, i, u), _mix(_dist, i, u), _mix(_heading, i, u), _mix(_tilt, i, u), _mix(_roll, i, u),
		9.0 * smoothstep(0.35, 1.6, rush(t)))


# The pose at `t`, with how it is moving: what the next flight is laid from.
func pose(t: float) -> Dictionary:
	var i := _index(t)
	var j := mini(i + 1, _dist.size() - 1)
	return {
		"at": place(t), "dist": dist_at(t), "heading": heading_at(t), "tilt": tilt_at(t), "roll": _mix(_roll, i, 0.0),
		"way": PackedFloat64Array([(_at[j * 3] - _at[i * 3]) * hz, (_at[j * 3 + 1] - _at[i * 3 + 1]) * hz, (_at[j * 3 + 2] - _at[i * 3 + 2]) * hz]),
		"ld_rate": (log(_dist[j]) - log(_dist[i])) * hz, "tilt_rate": (_tilt[j] - _tilt[i]) * hz,
	}


# The player's camera as a pose at rest.
static func pose_of(rig: CameraRig) -> Dictionary:
	return {"at": rig._t.duplicate(), "dist": rig.dist, "heading": rig.heading, "tilt": rig.tilt, "roll": 0.0}


# Where the eye itself stands over the planet at a sample: behind the place it looks at.
func eye_dir(i: int) -> Vector3:
	var up := Vector3(_at[i * 3], _at[i * 3 + 1], _at[i * 3 + 2])
	var f := RegionView.frame_at(up)
	var fwd: Vector3 = (f[1] as Vector3) * cos(_heading[i]) + (f[2] as Vector3) * sin(_heading[i])
	return (up * (1.0 + _dist[i] * sin(_tilt[i])) - fwd * _dist[i] * cos(_tilt[i])).normalized()


# How far above the ground the eye is at a sample (globe radii), as it will be flown.
func height_of_eye(main: Node, i: int) -> float:
	var up := Vector3(_at[i * 3], _at[i * 3 + 1], _at[i * 3 + 2])
	var f := RegionView.frame_at(up)
	var fwd: Vector3 = (f[1] as Vector3) * cos(_heading[i]) + (f[2] as Vector3) * sin(_heading[i])
	var eye := up * (_stand[i] + _dist[i] * sin(_tilt[i])) - fwd * _dist[i] * cos(_tilt[i])
	return eye.length() - 1.0 - _land(main, PackedVector3Array([eye.normalized()]))[0] * CameraRig.exaggeration_at(_dist[i])


# What the camera will see at `t` (RegionView.ahead): the eye, what it looks at and the view's sides.
func view(rig: CameraRig, t: float) -> Dictionary:
	var i := _index(minf(t, seconds))
	var up := Vector3(_at[i * 3], _at[i * 3 + 1], _at[i * 3 + 2])
	var f := RegionView.frame_at(up)
	var fwd: Vector3 = (f[1] as Vector3) * cos(_heading[i]) + (f[2] as Vector3) * sin(_heading[i])
	var back := up * sin(_tilt[i]) - fwd * cos(_tilt[i])
	var eye := up * _stand[i] + back * _dist[i]
	var over := up * cos(_tilt[i]) + fwd * sin(_tilt[i])
	var xf := Transform3D(Basis(over.cross(back).normalized(), over, back), eye)
	var size := rig.camera.get_viewport().get_visible_rect().size
	var lens := Projection.create_perspective(CameraRig.fov_at(_dist[i]) + 6.0, size.x / size.y, 0.00001, 100.0)
	var planes: Array[Plane] = []
	for p in 6:
		planes.append(xf * lens.get_projection_plane(p))
	return {"eye": eye, "target": up, "dist": _dist[i], "planes": planes}


func samples() -> int:
	return _dist.size()
