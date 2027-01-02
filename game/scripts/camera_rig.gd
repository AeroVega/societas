# One Continuous Zoom: the one camera, from the whole planet down to a
# village's rooftops. It looks at a point on the ground (`target`) from a
# distance (`dist`, globe radii from that point); everything else follows the
# distance: the tilt (straight down from orbit, toward the horizon near the
# ground), the field of view, the near plane, the relief's exaggeration and how
# low it may come (the homeland's detailed patch lets it come to walking height;
# elsewhere it stops at the globe's own detail). The wheel zooms toward the
# point under the pointer; right-drag slides the ground; middle-drag
# turns the view and, close in, tilts it. "Going to" a place is a flight: up,
# across and down again. A flight may end with the view `held` on its place: the
# wheel and a turn then keep that place where it stands on the screen, and any
# move over the ground lets go (travel.gd).
class_name CameraRig
extends Node3D

signal turned
signal zoomed

const MIN_DIST := 0.0000045     # about 29 m from the target on Earth
const MAX_DIST := 5.0           # the whole planet with room around it
# Thematic cartography zoom floor: thematic layers stay at regional/planetary map scale
# (~765 km on Earth by default, settable within [510 km, 1910 km]); only True colour
# unlocks the full continuous orbit-to-street range.
const THEMATIC_MIN_DIST := 0.12
const THEMATIC_MIN_FLOOR := 0.08
const THEMATIC_MIN_CEIL := 0.30
const THEMATIC_MIN_TILT := deg_to_rad(72.0)
const MAX_LENS := 9.0            # as low as the eye goes, the wheel narrows the view up to so many times: a hare is seen from where an ox was
const MIN_NEAR := 0.000001     # about 6 m, inside the floating-origin region
const FILM_CLEAR := 0.7        # a flight keeps this share of its height over the place looked at above the land under it
const WAY_STEPS := 240          # a flight's way over the ground is laid out in so many steps
const CARRY_S := 0.8           # a flight set off in the middle of another takes so long to lose the pace it had
const HOP := 0.1               # a held place found this many distances away is flown to, not slid to
const LOW_DIST := 0.03         # below this distance the land may stand in the way
const SIGHT_CLEAR := 0.045     # the line of sight to a place held passes over the land by this share of the distance
const SIGHT_FALL := 2.5
const MIN_TILT := deg_to_rad(10.0)
const MAX_TILT := deg_to_rad(90.0)
# The tilt the distance gives: LOW_TILT near the ground, rising to straight
# down at TILT_FLAT_DIST and above (see auto_tilt).
const LOW_TILT := deg_to_rad(18.0)
const TILT_LOW_DIST := 0.004
const TILT_FLAT_DIST := 0.6
# The player's own tilt counts fully below this distance and fades out by
# TILT_FREE_TOP, so from orbit the planet always sits in the middle.
const TILT_FREE_DIST := 0.3
const TILT_FREE_TOP := 0.6
# The relief's exaggeration: the patch's (1, its true height) below EXAG_NEAR, the globe's (30)
# above EXAG_FAR. Everything placed close up stands at the patch's.
const EXAG_NEAR := 0.2
const EXAG_FAR := 0.42
const ZOOM_STEP := 0.80         # one wheel notch
const HELD_STEP := 0.70         # and while the view holds a place, which the wheel can't lose
const FOLLOW_RATE := 10.0       # how fast distance and target catch up with a zoom (1/s)
const ORBIT_NEAREST := 1.35     # set_view's nearest, from the planet's centre (the old orbit camera's)
# A float32 point on the unit sphere is good to about 0.4 m on an Earth: too
# coarse for a camera 29 m from the ground, whose view would shake as it moved.
# The rig keeps the point it looks at in doubles, and close in the world is
# drawn about a nearby origin (`world_origin`, under `main.world_root`), so the
# numbers the GPU sees stay small. What is drawn close up never holds planet-space
# positions itself, which float32 would round to 0.4 m: each terrain tile's
# vertices are offsets from its anchor (the node's position), and the models'
# buffers offsets from a draw anchor near world_origin (SceneryView.REANCHOR).
# Anchors and world_origin are float32 values near each other, so the engine's
# sum of the two is exact. Planet-space helpers: eye, screen_point, behind,
# frustum, view_transform, ray_origin.
const ORIGIN_DIST := 0.02       # below this distance the world is drawn about world_origin
const ORIGIN_OUT := 0.038       # hysteresis exit so oscillating near ORIGIN_DIST never thrashes origin
const REBASE := 0.0005          # the origin follows when the ground point strays this far (about 3 km)
const SETTLE_RATE := 14.0       # how fast the pivot's and the clearance's heights follow the ground (1/s)
const SIDE_RATE := 5.0          # how fast the target takes its place beside a panel (1/s)
const SIDE_FULL := 0.3          # the sideways place counts fully below this distance
const SIDE_NONE := 1.0          # and not at all from here out

var main: Node
var camera: Camera3D
# What the camera looks at (unit vector), kept in doubles: see world_origin.
var target: Vector3:
	get:
		return _vec(_t)
	set(value):
		_t = _dnorm(_dvec(value))
var world_origin := Vector3.ZERO  # the planet-space point drawn at the scene's origin
var heading := 0.0              # 0: north is up the screen
var dist := 2.2                 # from the ground point looked at, in globe radii
var tilt_bias := 0.0            # the player's tilt, added to the distance's own
var held := false               # the view keeps to its target: the wheel zooms about it, and moving the ground lets go
# Where the target stands on the screen: this share of half the width left of the middle, so a
# place can stand in the middle of the map a panel leaves clear. From far out, the middle again.
var side := 0.0
var side_goal := 0.0

var lens := 1.0                 # how many times the view is narrowed (1: the distance's own)
var _lens_goal := 1.0
var thematic_min_dist := THEMATIC_MIN_DIST
var _last_thematic_limit_ms := -10000
var _target_dist := 2.2
var _t := _dnorm(PackedFloat64Array([0.0, 0.26, 0.97]))
var _goal := _t                 # where a zoom toward the pointer is taking the target
var _pivot_r := 1.0             # the ground's radius under the target, and as shown (smoothed)
var _pivot_shown := -1.0
var _clear_shown := -1.0
var _fly := {}                  # a flight in progress (fly_to)
var _pivot := Vector3.ZERO      # the point looked at on the ground (float32 copy, for picking)
var _pivot_key := ""
var _near_grade := 0.0
var _clear_r := 0.0
var _lift := 0.0                # how far the eye is raised to keep the land out of the picture (eased on the way down)
var _sight_tilt := 0.0          # the least tilt that sees a held place over the land before it, as shown (eased)
var _exaggeration_sent := -1.0
var _driven := {}               # the pose a film gives this frame (drive); empty: the player's camera
var _left := {}                 # what a film's last pose had beyond the player's camera, eased away

# Compatibility with the orbit camera's terms: the direction faced as yaw and
# pitch, and the distance from the planet's centre.
var yaw: float:
	get:
		return atan2(target.x, target.z)
var pitch: float:
	get:
		return asin(clampf(target.y, -1.0, 1.0))
var distance: float:
	get:
		return 1.0 + dist
var target_distance: float:
	get:
		return 1.0 + _target_dist
# The tilt above the horizon now (radians; 90 degrees looks straight down).
var tilt: float:
	get:
		return float(_driven["tilt"]) if not _driven.is_empty() else clampf(maxf(tilt_at(dist), _sight_tilt) + _leaving("tilt"), 0.0, PI)


func setup(main_node: Node) -> void:
	main = main_node


func _ready() -> void:
	camera = Camera3D.new()
	camera.name = "Camera"
	camera.fov = 40.0
	camera.near = 0.01
	camera.far = 100.0
	add_child(camera)
	_goal = _t
	_apply()


# --- The curve: what the distance decides -------------------------------------------

# Straight down from TILT_FLAT_DIST up; toward the horizon near the ground.
static func auto_tilt(d: float) -> float:
	var x := clampf(log(d / TILT_LOW_DIST) / log(TILT_FLAT_DIST / TILT_LOW_DIST), 0.0, 1.0)
	return lerpf(LOW_TILT, MAX_TILT, pow(smoothstep(0.0, 1.0, x), 2.5))


static func tilt_weight(d: float) -> float:
	return 1.0 - smoothstep(TILT_FREE_DIST, TILT_FREE_TOP, d)


func set_thematic_min_dist(d: float) -> void:
	thematic_min_dist = clampf(d, THEMATIC_MIN_FLOOR, THEMATIC_MIN_CEIL)
	if main != null and main.is_thematic():
		_target_dist = maxf(_target_dist, thematic_min_dist)
		if main.flat_map_active():
			main.flat_map._scale_goal = minf(main.flat_map._scale_goal, main.flat_map.max_scale())
			main.flat_map.zoom_scale = minf(main.flat_map.zoom_scale, main.flat_map.max_scale())


func _is_thematic() -> bool:
	return main != null and main.has_method("is_thematic") and main.is_thematic()


func _notify_thematic_limit() -> void:
	var now := Time.get_ticks_msec()
	if now - _last_thematic_limit_ms < 3500:
		return
	_last_thematic_limit_ms = now
	if main != null and main.ui != null:
		var km := roundi(thematic_min_dist * float(main.state.get("params", {}).get("radius_km", 6371.0)))
		main.ui.flash(Controls.text("Thematic maps stop at regional scale (~%s km) · {map_view_1} returns to True colour for ground view" % Part2Hud.num(km)))
		if main.ui.layers != null:
			main.ui.layers.pulse_zoom_limit()


func tilt_at(d: float) -> float:
	if _is_thematic():
		return clampf(auto_tilt(d) + tilt_bias * tilt_weight(d), THEMATIC_MIN_TILT, MAX_TILT)
	# At street level the bottom of the near plane can cut through the
	# ground. Keep that edge above the tangent plane through the target.
	var half_height := MIN_NEAR * tan(deg_to_rad(fov_at(d) * 0.5))
	var reach := maxf(d, MIN_DIST) - MIN_NEAR
	var clear_tilt := atan2(half_height + 0.0000003, reach)
	if _near_grade > 0.0 and camera:
		# The lower corners also extend sideways. Bound the rise in all
		# directions so orbiting a slope doesn't pump the camera up and down.
		var size := camera.get_viewport().get_visible_rect().size
		var half_width := half_height * size.x / maxf(size.y, 1.0)
		var span := Vector2(reach, half_height).length()
		var slope := _near_grade * (1.0 - smoothstep(0.00004, 0.00012, d))
		# Only the horizontal component of the span climbs the slope.
		# Using the full span forces a sudden 90 degree tilt at grade 1.
		var rise := sin(atan(slope)) * Vector2(span, half_width).length()
		clear_tilt = minf(MAX_TILT, clear_tilt + asin(minf(1.0, rise / span)))
	return clampf(auto_tilt(d) + tilt_bias * tilt_weight(d), maxf(MIN_TILT, clear_tilt), MAX_TILT)


static func exaggeration_at(d: float) -> float:
	return lerpf(RegionView.EXAGGERATION, Globe.EXAGGERATION, smoothstep(EXAG_NEAR, EXAG_FAR, d))


# A little wider near the ground, as an eye on a hill sees.
static func fov_at(d: float) -> float:
	return lerpf(46.0, 40.0, smoothstep(log(0.004), log(0.1), log(maxf(d, 1e-6))))


# How low the camera may come over a place: walking height in True colour;
# regional cartographic floor in thematic layers.
func min_dist_at(_dir: Vector3) -> float:
	return thematic_min_dist if _is_thematic() else MIN_DIST


# --- Moving the view -------------------------------------------------------------------

# Dragging stops on release. Carry the tangent frame with the surface so that
# the change of meridian at either pole never turns the picture.
func _transported_heading(to: PackedFloat64Array) -> float:
	var old := RegionView.frame_at(target)
	var forward: Vector3 = old[1] * cos(heading) + old[2] * sin(heading)
	var axis := _dcross(_t, to)
	if _dlen(axis) > 1e-15:
		forward = forward.rotated(_vec(_dnorm(axis)), _dangle(_t, to))
	var next := RegionView.frame_at(_vec(to))
	return atan2(forward.dot(next[2]), forward.dot(next[1]))


func _transport(to: PackedFloat64Array) -> void:
	heading = _transported_heading(to)
	_t = to


func drag(relative: Vector2) -> void:
	_stop_flight()
	if held and _sight_tilt > tilt_at(dist):   # let go, the view stays as it is
		_tilt_to(_sight_tilt)
	held = false
	var f := RegionView.frame_at(target)
	var fwd: Vector3 = (f[1] as Vector3) * cos(heading) + (f[2] as Vector3) * sin(heading)
	var right: Vector3 = fwd.cross(f[0])
	# One pixel on the tangent plane at the focus, accounting for the
	# viewport, zoom lens and foreshortening of the ground at low tilt.
	var height := maxf(camera.get_viewport().get_visible_rect().size.y, 1.0)
	var step := 2.0 * dist * tan(deg_to_rad(camera.fov * 0.5)) / (height * _pivot_r)
	var move := -right * relative.x + fwd * relative.y / maxf(sin(tilt), 0.25)
	if move.length() < 1e-9:
		return
	var axis := _dnorm(_dvec((f[0] as Vector3).cross(move)))
	var turn_by := move.length() * step
	_transport(_drotate(_t, axis, turn_by))
	_goal = _drotate(_goal, axis, turn_by)
	turned.emit()


# A held turn key or middle-drag turns and tilts about the point looked at.
func orbit(relative: Vector2) -> void:
	_stop_flight()
	heading -= relative.x * 0.005 / sqrt(lens)
	if relative.x != 0.0:
		turned.emit()
	_tilt_to(maxf(tilt_at(dist), _sight_tilt) + relative.y * 0.004)


# The player's own tilt, so that the view stands at `want` here.
func _tilt_to(want: float) -> void:
	var w := tilt_weight(dist)
	if w > 0.02:
		tilt_bias = (clampf(want, MIN_TILT, MAX_TILT) - auto_tilt(dist)) / w


# The wheel: closer (positive steps) or further, toward the point at `toward`
# (a unit vector on the ground; ZERO zooms on the middle of the view).
func zoom(steps: float, toward := Vector3.ZERO) -> void:
	var thematic := _is_thematic()
	var min_allowed := thematic_min_dist if thematic else MIN_DIST
	if held and flying():   # on its way still: it ends nearer or farther
		_fly["l1"] = clampf(float(_fly["l1"]) + steps * log(HELD_STEP), log(min_allowed), log(MAX_DIST))
		return
	_stop_flight()
	var from := _target_dist
	var lowest := min_dist_at(_vec(_goal))
	if thematic:
		_lens_goal = 1.0
		if steps > 0.0 and from <= lowest * 1.005:
			_target_dist = maxf(_target_dist, lowest)
			_notify_thematic_limit()
			return
		var next_d := clampf(_target_dist * pow(HELD_STEP if held else ZOOM_STEP, steps), lowest, MAX_DIST)
		if steps > 0.0 and next_d <= lowest * 1.005 and from > lowest * 1.005:
			_notify_thematic_limit()
		_target_dist = next_d
		if _target_dist != from:
			zoomed.emit()
		if toward != Vector3.ZERO and not held and _target_dist != from:
			var share := 1.0 - _target_dist / from
			if share < 0.0:
				share *= 1.0 - smoothstep(0.4, 1.2, _target_dist)
			var to := _dnorm(_dvec(toward))
			var a := _dangle(_goal, to)
			if a > 1e-12 and a < 1.2:
				_goal = _drotate(_goal, _dnorm(_dcross(_goal, to)), clampf(a * share, -0.6, 0.6))
		return
	if (steps > 0.0 and from <= lowest * 1.0001) or (steps < 0.0 and _lens_goal > 1.0):
		_lens_goal = clampf(_lens_goal / pow(ZOOM_STEP, steps), 1.0, MAX_LENS)
		if toward != Vector3.ZERO and not held and steps > 0.0 and lens < MAX_LENS * 0.98:
			# What is pointed at comes to the middle as the view narrows.
			var there := _dnorm(_dvec(toward))
			if _dangle(_goal, there) < 0.0002:
				_goal = _dslerp(_goal, there, clampf(1.0 - pow(ZOOM_STEP, steps), 0.0, 1.0))
		return
	_target_dist = clampf(_target_dist * pow(HELD_STEP if held else ZOOM_STEP, steps), minf(lowest, from), MAX_DIST)
	if _target_dist != from:
		zoomed.emit()
	if toward != Vector3.ZERO and not held and _target_dist != from:
		# The point under the pointer stays under it: the target moves toward
		# it in step with the distance (and away from it zooming out).
		var share := 1.0 - _target_dist / from
		if share < 0.0:
			# Going out, less so as the planet comes into view: it ends in the middle.
			share *= 1.0 - smoothstep(0.4, 1.2, _target_dist)
		var to := _dnorm(_dvec(toward))
		var a := _dangle(_goal, to)
		if a > 1e-12 and a < 1.2:
			_goal = _drotate(_goal, _dnorm(_dcross(_goal, to)), clampf(a * share, -0.6, 0.6))


# Instantly: face a direction from yaw and pitch at a distance from the
# planet's centre (no nearer than the orbit camera's 1.35), looking straight
# down (the orbit camera's terms, which the film and the tool runs use).
func set_view(new_yaw: float, new_pitch: float, new_distance: float) -> void:
	var p := clampf(new_pitch, -PI / 2, PI / 2)
	tilt_bias = 0.0
	frame(Vector3(sin(new_yaw) * cos(p), sin(p), cos(new_yaw) * cos(p)), clampf(new_distance, ORBIT_NEAREST, 1.0 + MAX_DIST) - 1.0, 0.0)


# Instantly: look at `at` from `d` with a heading, and a tilt (radians; NAN
# keeps the distance's own). For scripted shots.
func frame(at: Vector3, d: float, new_heading: float, new_tilt := NAN) -> void:
	_stop_flight()
	held = false
	lens = 1.0
	_lens_goal = 1.0
	side = 0.0
	side_goal = 0.0
	_t = _dnorm(_dvec(at))
	_goal = _t
	dist = clampf(d, min_dist_at(at), MAX_DIST)
	_target_dist = dist
	heading = new_heading
	if not is_nan(new_tilt):
		var w := tilt_weight(dist)
		tilt_bias = (clampf(new_tilt, MIN_TILT, MAX_TILT) - auto_tilt(dist)) / w if w > 0.02 else 0.0
	_lift = 0.0
	_sight_tilt = 0.0
	_apply()
	# A cut: what the distance decides (the close detail, the haze) follows at once.
	if main and main.region_view:
		main.region_view.sync_now()


# Where the camera looks, in doubles: latitude and longitude in degrees, east positive
# (as automation.gd's lat_lon_dir).
func lat_lon() -> PackedFloat64Array:
	return _lat_lon(_t)


static func lat_lon_of(dir: Vector3) -> PackedFloat64Array:
	return _lat_lon(_dnorm(_dvec(dir)))


static func _lat_lon(d: PackedFloat64Array) -> PackedFloat64Array:
	return PackedFloat64Array([rad_to_deg(asin(clampf(d[1], -1.0, 1.0))), rad_to_deg(atan2(-d[2], d[0]))])


# Instantly: a view kept as latitude and longitude, in doubles (frame's float32 place is good to 0.4 m).
func frame_lat_lon(lat: float, lon: float, d: float, new_heading: float, new_tilt: float) -> void:
	var la := deg_to_rad(lat)
	var lo := deg_to_rad(lon)
	var at := PackedFloat64Array([cos(la) * cos(lo), sin(la), -cos(la) * sin(lo)])
	frame(_vec(at), d, new_heading, new_tilt)
	_t = _dnorm(at)
	_goal = _t
	_apply()


# Flies to look at a direction from a distance: up, across and down again,
# or a cut with reduced motion. `seconds` < 0 picks a time from the journey. The
# place ends `to_side` of the middle (see `side`). It sets off after `wait` seconds.
func fly_to(direction: Vector3, to_dist: float, seconds := -1.0, to_side := 0.0, wait := 0.0) -> void:
	held = false
	var pace := _pace()
	var to := direction.normalized()
	var floor_d := min_dist_at(to)
	var d1 := clampf(to_dist, floor_d if _is_thematic() else minf(floor_d, _target_dist), MAX_DIST)
	if main and main.playtest:
		main.playtest.flew(to, d1, UiMotion.reduced())
	var d0 := dist
	var arc := _dangle(_t, _dvec(to))
	# High enough to see both ends at the top of the arc.
	var peak := maxf(maxf(d0, d1), minf(arc * 1.6, MAX_DIST))
	# Local hops inside known land stay low; intercontinental flights arc over the globe.
	if main and main.region_view and main.region_view.close and d1 < RegionView.CLOSE_IN \
			and arc < 0.25 and main.region_view.detail_at(to) > 0.5 \
			and main.region_view.detail_at(target.slerp(to, 0.5).normalized()) > 0.3:
		peak = minf(peak, maxf(maxf(d0, d1), RegionView.CLOSE_IN * 0.9))
	if seconds < 0.0:
		seconds = clampf(0.8 + 0.35 * log(peak / minf(d0, d1)) / log(2.0), 0.6, 3.0)
	if seconds <= 0.02 or UiMotion.reduced():
		frame(to, d1, heading)
		side = to_side
		side_goal = to_side
		_apply()
		return
	side_goal = to_side
	var l0 := log(d0)
	var l1 := log(d1)
	var lp := log(peak)
	var there := _dnorm(_dvec(to))
	_fly = {"from": _t, "to": there, "goal": there, "l0": l0, "l1": l1, "lc": 2.0 * lp - 0.5 * (l0 + l1), "t": -wait, "T": seconds}
	_fly["way"] = _lay_way(_fly)
	if wait <= 0.0:
		_fly.merge(pace)


# How much of the way over the ground lies behind at each step of a flight. The ground passes at a pace set
# by the height: most of the way is made while the camera is high, and it comes down over the place itself.
# (Shared out by time alone, a flight begun high and near its end went the last kilometres among the hills.)
static func _lay_way(fly: Dictionary) -> PackedFloat64Array:
	var out := PackedFloat64Array([0.0])
	var sum := 0.0
	for i in WAY_STEPS:
		var s := (i + 0.5) / WAY_STEPS
		sum += exp(_log_dist(fly, smoothstep(0.0, 1.0, s))) * s * (1.0 - s)
		out.append(sum)
	for i in out.size():
		out[i] /= sum
	return out


# Distance on a curve in log space that rises to the peak and comes down.
static func _log_dist(fly: Dictionary, e: float) -> float:
	return (1.0 - e) * (1.0 - e) * float(fly["l0"]) + 2.0 * e * (1.0 - e) * float(fly["lc"]) + e * e * float(fly["l1"])


# Where a flight has the view at `t`: the point looked at and the distance's logarithm.
static func _along(fly: Dictionary, t: float) -> Array:
	var s := clampf(t / float(fly["T"]), 0.0, 1.0)
	var way: PackedFloat64Array = fly["way"]
	var x := s * WAY_STEPS
	var i := mini(int(x), WAY_STEPS - 1)
	var at := _dslerp(fly["from"], fly["to"], lerpf(way[i], way[i + 1], x - i))
	var ld := _log_dist(fly, smoothstep(0.0, 1.0, s))
	if fly.has("axis"):   # what is left of the pace it set off with
		var b := minf(CARRY_S, float(fly["T"]) * 0.6)
		var g := t * pow(1.0 - t / b, 3.0) if t > 0.0 and t < b else 0.0
		at = _drotate(at, fly["axis"], float(fly["turning"]) * g)
		ld += float(fly["zooming"]) * g
	return [at, ld]


# How a flight under way is moving: over the ground (an axis and radians a second) and in distance
# (its logarithm, a second). Another set off now takes it over, so the view neither stops nor jumps.
func _pace() -> Dictionary:
	if _fly.is_empty() or float(_fly["t"]) <= 0.0:
		return {}
	var t := float(_fly["t"])
	var a := _along(_fly, maxf(t - 0.02, 0.0))
	var b := _along(_fly, t)
	var dt := t - maxf(t - 0.02, 0.0)
	var axis := _dcross(a[0], b[0])
	if dt <= 0.0:
		return {}
	return {"axis": _dnorm(axis), "turning": _dlen(axis) / dt, "zooming": (float(b[1]) - float(a[1])) / dt}


# The flight under way (or none) also turns the view to a heading and gives it the player's tilt. Broken off,
# it leaves both where they are.
func turn_to(new_heading: float, bias: float) -> void:
	if _fly.is_empty():
		heading = new_heading
		tilt_bias = bias
		return
	_fly["turn"] = angle_difference(_transported_heading(_fly["goal"]), new_heading)
	_fly["turned"] = 0.0
	_fly["h1"] = new_heading
	_fly["b0"] = tilt_bias
	_fly["b1"] = bias


# Where the view faces once it has arrived, and the player's tilt there.
func destination_heading() -> float:
	if _fly.is_empty():
		return heading
	return float(_fly["h1"]) if _fly.has("h1") else _transported_heading(_fly["goal"])


func destination_tilt() -> float:
	return float(_fly.get("b1", tilt_bias))


# The rest of a flight at once.
func arrive() -> void:
	if _fly.is_empty():
		return
	_fly.erase("axis")
	_fly["to"] = _fly["goal"]
	_fly["t"] = _fly["T"]
	side = side_goal
	_lift = 0.0
	_sight_tilt = 0.0
	_process(0.0)
	_apply()
	if main and main.region_view:
		main.region_view.sync_now()


func flying() -> bool:
	return not _fly.is_empty()


func flight_seconds() -> float:
	return float(_fly["T"]) if flying() else 0.0


# Where the view is going, or is: the unit direction looked at, and from how far.
func destination() -> Vector3:
	return _vec(_fly["goal"]) if flying() else _vec(_goal)


func destination_dist() -> float:
	return exp(float(_fly["l1"])) if flying() else _target_dist


# Looks at a place from a distance now, and holds it: each frame of following something that moves.
func track(at: PackedFloat64Array, d: float) -> void:
	_stop_flight()
	_t = at
	_goal = at
	dist = clampf(d, MIN_DIST, MAX_DIST)
	_target_dist = dist
	held = true


# The point on the ground looked at, as this frame shows it; and from another point, exact however close.
func standing() -> Vector3:
	return _vec(_dscale(_t, _pivot_shown))


func standing_from(origin: Vector3) -> Vector3:
	var p := _dscale(_t, _pivot_shown)
	return Vector3(p[0] - origin.x, p[1] - origin.y, p[2] - origin.z)


# The place held turns out to stand a little elsewhere (its town is laid out as the land comes
# in, or it moves): the view goes on to it.
func recentre(direction: Vector3) -> void:
	var to := _dnorm(_dvec(direction))
	if flying():
		_fly["goal"] = to
	elif _dangle(_goal, to) > dist * HOP:
		var narrowed := _lens_goal
		fly_to(_vec(to), _target_dist, -1.0, side_goal)
		held = true
		narrow_to(narrowed)
	else:
		_goal = to


# --- A film's camera (scripts/life) ------------------------------------------------------

# One frame of a flight laid out beforehand: the point looked at (a unit vector in doubles), the
# radius it stands at, how far off, and the heading, tilt and roll (radians). `wide` opens the
# lens by so many degrees. Held until the next call or `release`.
func drive(at: PackedFloat64Array, pivot_r: float, d: float, new_heading: float, new_tilt: float, roll := 0.0, wide := 0.0) -> void:
	_fly = {}
	held = false
	side = 0.0
	side_goal = 0.0
	_left = {}
	_sight_tilt = 0.0
	_t = at
	_goal = _t
	dist = d
	_target_dist = d
	heading = new_heading
	_driven = {"r": pivot_r, "tilt": new_tilt, "roll": roll, "wide": wide}


func driven() -> bool:
	return not _driven.is_empty()


# The camera is the player's again, from where the film left it. What it may not keep (a roll, a
# tilt the distance does not allow) eases away over `seconds`.
func release(seconds := 0.9) -> void:
	if _driven.is_empty():
		return
	var was: Dictionary = _driven
	_driven = {}
	heading = wrapf(heading, -PI, PI)
	dist = clampf(dist, MIN_DIST, MAX_DIST)
	_target_dist = dist
	var w := tilt_weight(dist)
	tilt_bias = (clampf(float(was["tilt"]), MIN_TILT, MAX_TILT) - auto_tilt(dist)) / w if w > 0.02 else 0.0
	_left = {"tilt": float(was["tilt"]) - tilt_at(dist), "roll": was["roll"], "wide": was["wide"], "t": 0.0,
		"T": 0.01 if UiMotion.reduced() else maxf(seconds, 0.01)}


func _leaving(what: String) -> float:
	if _left.is_empty():
		return 0.0
	return float(_left[what]) * (1.0 - smoothstep(0.0, 1.0, float(_left["t"]) / float(_left["T"])))


func _stop_flight() -> void:
	if not _fly.is_empty():
		_fly = {}
		_target_dist = dist
		_goal = _t


# Where the flight under way ends, the view narrows so many times (at once, where nothing is in flight).
func narrow_to(times: float) -> void:
	if _fly.is_empty():
		_lens_goal = clampf(times, 1.0, MAX_LENS)
	else:
		_fly["lens"] = clampf(times, 1.0, MAX_LENS)


# The orbit camera's glide to face a direction at a distance from the centre.
func focus_on(direction: Vector3, new_distance: float, seconds := -1.0) -> void:
	fly_to(direction, new_distance - 1.0, seconds)


# --- Each frame ---------------------------------------------------------------------------

func _process(delta: float) -> void:
	if main != null and main.has_method("flat_map_active") and main.flat_map_active():
		return
	if not _driven.is_empty():
		_apply(delta)
		return
	if not _left.is_empty():
		_left["t"] = float(_left["t"]) + delta
		if float(_left["t"]) >= float(_left["T"]):
			_left = {}
	side = lerpf(side, side_goal, 1.0 - exp(-SIDE_RATE * delta)) if absf(side - side_goal) > 1e-4 else side_goal
	if not _fly.is_empty():
		_fly["t"] = float(_fly["t"]) + delta
		var s := clampf(float(_fly["t"]) / float(_fly["T"]), 0.0, 1.0)
		# The place turned out to stand elsewhere: the way bends there, no faster than the height allows.
		var off := _dangle(_fly["to"], _fly["goal"])
		if off > 1e-12:
			_fly["to"] = _dslerp(_fly["to"], _fly["goal"], minf(1.0 - exp(-FOLLOW_RATE * delta), 2.0 * dist * delta / off))
		var now := _along(_fly, float(_fly["t"]))
		dist = clampf(exp(float(now[1])), MIN_DIST, MAX_DIST)
		_target_dist = dist
		_lens_goal = 1.0
		lens = lerpf(lens, 1.0, 1.0 - exp(-FOLLOW_RATE * delta))
		_transport(now[0])
		_goal = _t
		if _fly.has("h1"):
			var turned := smoothstep(0.0, 1.0, s)
			# Turn relative to the transported frame even on a polar return.
			heading += float(_fly["turn"]) * (turned - float(_fly["turned"]))
			_fly["turned"] = turned
			if s >= 1.0:
				heading = float(_fly["h1"])
			tilt_bias = lerpf(float(_fly["b0"]), float(_fly["b1"]), turned)
		if s >= 1.0:
			var goal: PackedFloat64Array = _fly["goal"]
			var kept := held
			_lens_goal = float(_fly.get("lens", 1.0))
			_fly = {}
			if _dangle(_t, goal) > 1e-12:
				recentre(_vec(goal))
				held = kept
	else:
		var k := 1.0 - exp(-FOLLOW_RATE * delta)
		# Panning off the detailed land, or entering a thematic map, lifts the camera to its floor.
		_target_dist = maxf(_target_dist, min_dist_at(target))
		if _is_thematic():
			_lens_goal = 1.0
		lens = exp(lerpf(log(lens), log(_lens_goal), k))
		if absf(lens - _lens_goal) < 0.001:
			lens = _lens_goal
		dist = exp(lerpf(log(dist), log(_target_dist), k))
		if _dangle(_t, _goal) > 1e-12:
			_transport(_dslerp(_t, _goal, k))
	_apply(delta)


# The ground under a place as it is drawn (the patch's detail over the patch,
# the globe's elsewhere), so the pivot sits on the land it looks at.
func surface_at(dir: Vector3) -> Vector3:
	if main == null or main.sim == null or not main.state.get("has_planet", false):
		return dir
	var rv: RegionView = main.region_view
	var on_patch := rv != null and rv.terrain_at(dir)
	var pts: PackedVector3Array = main.sim.surface_points(rv.center if rv else Vector3.UP, rv.radius_km if rv else 0.0,
		PackedVector3Array([dir.normalized()]), main.globe.exaggeration_now, on_patch)
	return pts[0] if pts.size() == 1 else dir.normalized()


# Sample a ring about the pivot once per target or terrain change. Opposite
# samples cancel radius rounding at the centre. The ring spans the near corners.
func _ground_grade(up: Vector3, north: Vector3, east: Vector3) -> float:
	var rv: RegionView = main.region_view
	if rv == null or not rv.terrain_at(up):
		return 0.0
	var dirs := PackedVector3Array()
	var radius := maxf(MIN_NEAR * 1.25, 0.000006) + absf(_aside())
	for i in 12:
		var angle := i * TAU / 12.0
		dirs.append(up + (north * cos(angle) + east * sin(angle)) * radius)
	var pts: PackedVector3Array = main.sim.surface_points(rv.center, rv.radius_km, dirs, main.globe.exaggeration_now, true)
	var grade := 0.0
	for i in pts.size() / 2:
		grade = maxf(grade, absf((pts[i] - pts[i + 6]).dot(up)) / (2.0 * radius))
	var centre := surface_at(up)
	for point in pts:
		grade = maxf(grade, (point - centre).dot(up) / radius)
	return grade / cos(PI / 12.0)


func _surface_key(dir: Vector3) -> String:
	var rv: RegionView = main.region_view if main else null
	return "%s|%.3f|%s|%s" % [str(dir), main.globe.exaggeration_now if main else 0.0,
		str(rv.terrain_revision) if rv else "", str(main.state.get("version", 0)) if main and not main.state.get("locked", false) else ""]


func _apply(delta := -1.0) -> void:
	if camera == null:
		return
	# The relief flattens as the camera comes down to where things stand.
	if main and main.globe:
		var exag := exaggeration_at(dist)
		# Small steps are skipped, but the ends are always reached exactly: what is
		# placed close up must stand on the patch's own relief, not 1.002.
		var at_end := exag == RegionView.EXAGGERATION or exag == Globe.EXAGGERATION
		if absf(exag - _exaggeration_sent) > 0.01 or (at_end and exag != _exaggeration_sent):
			_exaggeration_sent = exag
			main.globe.set_exaggeration(exag)
	var aim := target
	var f := RegionView.frame_at(aim)
	var up: Vector3 = f[0]
	var fwd: Vector3 = (f[1] as Vector3) * cos(heading) + (f[2] as Vector3) * sin(heading)
	# The heights the camera stands on follow the ground smoothly: a float32
	# surface sample moves in steps of about 0.4 m, and the drawn ground
	# changes as tiles refine and the relief's exaggeration eases.
	var settle := 1.0 if delta < 0.0 else 1.0 - exp(-SETTLE_RATE * delta)
	var film := not _driven.is_empty()
	if film:
		_pivot_r = _driven["r"]
		_pivot_shown = _pivot_r
		_pivot_key = ""
		_near_grade = 0.0
	elif main:
		var street := dist < 0.00012
		var key := _surface_key(aim) + ("|street" if street else "")
		if key != _pivot_key:
			_pivot_key = key
			_pivot_r = surface_at(aim).length()
			_near_grade = _ground_grade(up, f[1], f[2]) if street else 0.0
	else:
		_pivot_r = 1.0
	_pivot_shown = _pivot_r if _pivot_shown < 0.0 else lerpf(_pivot_shown, _pivot_r, settle)
	var pivot := _dscale(_t, _pivot_shown)
	_pivot = _vec(pivot)
	if not film:
		_see_over(pivot, up, fwd, delta)
	var t := tilt
	var back := up * sin(t) - fwd * cos(t)
	var aside := fwd.cross(up) * _aside()
	var pos := PackedFloat64Array([pivot[0] + back.x * dist + aside.x, pivot[1] + back.y * dist + aside.y, pivot[2] + back.z * dist + aside.z])
	if film and main and dist < LOW_DIST:
		_clear_r = surface_at(_vec(_dnorm(pos))).length()
		_clear_shown = _clear_r if _clear_shown < 0.0 or _clear_r > _clear_shown else lerpf(_clear_shown, _clear_r, settle)
		var lowest := _clear_shown + maxf(MIN_DIST * 0.12, FILM_CLEAR * dist * sin(t))
		if _dlen(pos) < lowest:
			pos = _dscale(_dnorm(pos), lowest)
			back = Vector3(pos[0] - pivot[0] - aside.x, pos[1] - pivot[1] - aside.y, pos[2] - pivot[2] - aside.z).normalized()
	else:
		_clear_shown = -1.0
	if not film and main and dist < LOW_DIST:
		# Never inside a hill, nor a hill inside the picture's near edge.
		var need := _lift_needed(pos, pivot, aside, up, fwd)
		_lift = need if need > _lift else lerpf(_lift, need, settle)
		if _lift > 0.0:
			pos = _dscale(_dnorm(pos), _dlen(pos) + _lift)
			back = Vector3(pos[0] - pivot[0] - aside.x, pos[1] - pivot[1] - aside.y, pos[2] - pivot[2] - aside.z).normalized()
	else:
		_lift = 0.0
	# Close in, the world is drawn about a point near the ground looked at.
	var o := Vector3.ZERO
	if main and (dist < ORIGIN_DIST or (world_origin != Vector3.ZERO and dist < ORIGIN_OUT)):
		o = world_origin
		if o == Vector3.ZERO or Vector3(pivot[0] - o.x, pivot[1] - o.y, pivot[2] - o.z).length() > REBASE:
			o = _vec(pivot)
	_set_origin(o)
	var cam_up := up * cos(t) + fwd * sin(t)
	var x := cam_up.cross(back)
	if x.length() < 1e-6:
		x = fwd.cross(back)
	x = x.normalized()
	var roll: float = _driven["roll"] if film else _leaving("roll")
	if roll != 0.0:
		x = x.rotated(back, roll)
	var local := Vector3(pos[0] - o.x, pos[1] - o.y, pos[2] - o.z)
	camera.global_transform = Transform3D(Basis(x, back.cross(x).normalized(), back), local)
	camera.fov = fov_at(dist) + (float(_driven["wide"]) if film else _leaving("wide"))
	if lens > 1.0 and not film:
		camera.fov = rad_to_deg(2.0 * atan(tan(deg_to_rad(camera.fov) * 0.5) / lens))
	# Draw through nearby crowns only on a held settlement visit.
	var visit := Vector4.ZERO
	if held and dist < 0.00005 and main and main.travel and main.society_view and main.society_view.places and main.travel.mark.has("group") \
			and main.society_view.places.camp_sites.has(main.travel.mark.group):
		var width := 12.0 / _planet_m() * (1.0 - smoothstep(0.000025, 0.00005, dist))
		visit = Vector4(aim.x, aim.y, aim.z, width)
	RenderingServer.global_shader_parameter_set("u_visit_site", visit)
	# Shorten the far plane down here to preserve the inverse projection.
	var near := dist * 0.05
	if film:
		# A flight passes over hills lower than its distance alone would say.
		near = minf(near, 0.3 * dist * sin(maxf(t, 0.05)))
		if _clear_shown >= 0.0:
			near = minf(near, 0.3 * (_dlen(pos) - _clear_r))
	camera.near = clampf(near, MIN_NEAR, 0.01)
	camera.far = lerpf(0.5, 100.0, smoothstep(0.0002, 0.015, dist))


# On its way to a place, or holding one, the view tilts up as far as it must to see that place over the
# land that stands before it.
func _see_over(pivot: PackedFloat64Array, up: Vector3, fwd: Vector3, delta: float) -> void:
	var need := 0.0
	if main and (held or flying()) and dist < LOW_DIST:
		var t := tilt_at(dist)
		var flat := dist * cos(t)
		var dirs := PackedVector3Array()
		var at := _vec(pivot)
		var foot := fwd.cross(up) * _aside() - fwd * flat   # under the eye, which stands aside for an open panel
		for i in 16:
			dirs.append((at + foot * (0.2 + 0.8 * i / 15.0)).normalized())
		var land := _surface_at_all(dirs)
		for p in land:
			var from := p - at
			var off := -from.dot(fwd)
			if off > 0.0:
				need = maxf(need, atan2(from.dot(up) + SIGHT_CLEAR * dist, off))
		need = minf(need, MAX_TILT) if need > t else 0.0
	if delta < 0.0 or need > _sight_tilt:
		_sight_tilt = need
		return
	var own := tilt_at(dist)
	var shown := maxf(_sight_tilt, own)
	var goal := maxf(need, own)
	shown = lerpf(shown, goal, 1.0 - exp(-SIGHT_FALL * delta))
	_sight_tilt = shown if shown > own + 1e-5 else 0.0


# How far the eye must rise so that neither it nor the lower edge of the near plane is in the land.
func _lift_needed(pos: PackedFloat64Array, pivot: PackedFloat64Array, aside: Vector3, up: Vector3, fwd: Vector3) -> float:
	var near := clampf(dist * 0.05, MIN_NEAR, 0.01)
	var size := camera.get_viewport().get_visible_rect().size
	var high := near * tan(deg_to_rad(fov_at(dist) * 0.5)) / lens
	var wide := high * size.x / maxf(size.y, 1.0)
	var right := fwd.cross(up)
	var from := _dlen(pos)
	var lift := 0.0
	for round_ in 3:   # raised, it looks down more steeply: the edge comes lower again
		var eye := _dscale(_dnorm(pos), from + lift)
		var back := Vector3(eye[0] - pivot[0] - aside.x, eye[1] - pivot[1] - aside.y, eye[2] - pivot[2] - aside.z).normalized()
		var over := back.cross(right).normalized()
		if over.dot(up) < 0.0:
			over = -over
		var edge := -back * near - over * high
		var points := PackedVector3Array([Vector3.ZERO])
		for x in range(-2, 3):
			points.append(edge + right * (wide * x * 0.5))
		for x in [-1, 1]:
			points.append(-back * near + over * high + right * (wide * x))
		var dirs := PackedVector3Array()
		for p in points:
			dirs.append(_vec(_dnorm(PackedFloat64Array([eye[0] + p.x, eye[1] + p.y, eye[2] + p.z]))))
		var land := _surface_at_all(dirs)
		var short := 0.0
		for i in points.size():
			var p := points[i]
			var clear := MIN_DIST * 0.12 if i == 0 else 3e-7
			short = maxf(short, land[i].length() + clear - _dlen(PackedFloat64Array([eye[0] + p.x, eye[1] + p.y, eye[2] + p.z])))
		if short <= 0.0:
			break
		lift += short * 1.25
	return lift


# How far the camera stands to the right of its target, so the target stands left of the middle (globe radii).
func _aside() -> float:
	if side == 0.0 or not _driven.is_empty():
		return 0.0
	var size := camera.get_viewport().get_visible_rect().size
	return side * (1.0 - smoothstep(SIDE_FULL, SIDE_NONE, dist)) * dist * tan(deg_to_rad(fov_at(dist) * 0.5)) / lens * size.x / maxf(size.y, 1.0)


func _exit_tree() -> void:
	RenderingServer.global_shader_parameter_set("u_visit_site", Vector4.ZERO)
	RenderingServer.global_shader_parameter_set("u_world_origin", Vector3.ZERO)


func _set_origin(o: Vector3) -> void:
	if o == world_origin and (main == null or main.world_root == null or main.world_root.position == -o):
		return
	world_origin = o
	if main and main.world_root:
		main.world_root.position = -o
	RenderingServer.global_shader_parameter_set("u_world_origin", o)


# --- Planet space ----------------------------------------------------------------------
# The camera node lives in the drawn space (planet space less world_origin).
# Code that works with places on the planet uses these instead of the camera's own.

# The camera's position on the planet's scale (planet radii from its centre).
func eye() -> Vector3:
	return camera.global_position + world_origin


# The same in doubles, finer than float32's 0.4 m: for what moves past the camera drop by drop.
func eye_exact() -> PackedFloat64Array:
	var c := camera.global_position
	return PackedFloat64Array([float(world_origin.x) + c.x, float(world_origin.y) + c.y, float(world_origin.z) + c.z])


# A frame set about the camera, in the drawn space, for a node that is not under `main.world_root`.
func about_eye(basis: Basis) -> Transform3D:
	return Transform3D(basis, camera.global_position)


# A planet-space point on the screen, exactly: the subtraction happens before the camera's.
func screen_point(p: Vector3) -> Vector2:
	var local := p - world_origin
	# Godot treats a clip w below 1e-5 as zero. Project in camera space
	# without that absolute cutoff when the target is only metres away.
	if dist < 0.0001:
		var v := camera.global_transform.affine_inverse() * local
		var size := camera.get_viewport().get_visible_rect().size
		var focal := size.y * 0.5 / tan(deg_to_rad(camera.fov * 0.5))
		return size * 0.5 + Vector2(v.x, -v.y) * (focal / maxf(-v.z, 1e-10))
	return camera.unproject_position(local)


func behind(p: Vector3) -> bool:
	return camera.is_position_behind(p - world_origin)


# The view frustum's planes in planet space.
func frustum() -> Array[Plane]:
	var out: Array[Plane] = []
	for p: Plane in camera.get_frustum():
		out.append(Plane(p.normal, p.d + p.normal.dot(world_origin)))
	return out


# The camera's transform in planet space, for native screen queries.
func view_transform() -> Transform3D:
	var xf := camera.get_camera_transform()
	xf.origin += world_origin
	return xf


func ray_origin(screen_pos: Vector2) -> Vector3:
	return camera.project_ray_origin(screen_pos) + world_origin


# How far the screen reaches over the ground from the point looked at
# (radians): the farthest of its corners and edges' middles on the globe, or
# the horizon where one looks past it.
func reach() -> float:
	if camera == null:
		return 0.0
	var size := camera.get_viewport().get_visible_rect().size
	var e := eye()
	var horizon := acos(clampf(1.0 / maxf(e.length(), 1.0), 0.0, 1.0)) + e.normalized().angle_to(target)
	var far := 0.0
	for fx: float in [0.0, 0.5, 1.0]:
		for fy: float in [0.0, 0.5, 1.0]:
			if fx == 0.5 and fy == 0.5:
				continue
			var at := Vector2(fx * size.x, fy * size.y)
			var origin := ray_origin(at)
			var dir := camera.project_ray_normal(at)
			var b := origin.dot(dir)
			var disc := b * b - (origin.dot(origin) - 1.0)
			var t := -b - sqrt(disc) if disc >= 0.0 else -1.0
			far = maxf(far, horizon if t < 0.0 else (origin + dir * t).normalized().angle_to(target))
	return minf(far, horizon)


# Ray from the camera through a screen point, intersected with the globe.
# Returns the unit direction on the sphere, or Vector3.ZERO if it misses.
func pick(screen_pos: Vector2, radius := 1.0) -> Vector3:
	var origin := ray_origin(screen_pos)
	var dir := camera.project_ray_normal(screen_pos)
	# At roof height the sea-level sphere can be kilometres behind
	# the point being aimed at. Refine against the drawn terrain.
	if radius == 1.0 and dist < 0.05 and main and main.region_view.low:
		var surface: Vector3 = main.sim.surface_hit(world_origin, camera.project_ray_origin(screen_pos),
			dir, main.globe.exaggeration_now, camera.far)
		if surface != Vector3.ZERO:
			return surface
		var at := _pivot
		for i in 5:
			var up := at.normalized()
			var incidence := -dir.dot(up)
			if incidence < 0.04:
				break
			var t_ground := (origin - at).dot(up) / incidence
			if t_ground < 0.0 or t_ground > dist * 12.0:
				break
			var hit := origin + dir * t_ground
			var next := surface_at(hit.normalized())
			if next.distance_squared_to(at) < 1e-14 or i == 4:
				return hit.normalized()
			at = next
	var b := origin.dot(dir)
	if radius == 1.0:
		return _pick_relief(origin, dir, b)
	var disc := b * b - origin.dot(origin) + radius * radius
	if disc < 0.0:
		return Vector3.ZERO
	var t := -b - sqrt(disc)
	if t < 0.0:
		return Vector3.ZERO
	return (origin + dir * t).normalized()


# Where a ray first meets the land as drawn: high ground stands in front of what lies behind it,
# and above the sea's own horizon. Walks from the highest the land can stand down to the sea.
func _pick_relief(origin: Vector3, dir: Vector3, b: float) -> Vector3:
	var relief: Dictionary = main.state.get("relief", {}) if main else {}
	var top: float = 1.0 + float(relief.get("max_height_m", 9000.0)) * main.globe.exaggeration_now / _planet_m() if main else 1.0
	var off := origin.dot(origin) - b * b   # the ray's nearest approach to the centre, squared
	if off >= top * top:
		return Vector3.ZERO
	var from := maxf(-b - sqrt(top * top - off), 0.0)
	var to := -b - sqrt(1.0 - off) if off < 1.0 else -b + sqrt(top * top - off)
	if to <= 0.0:
		return Vector3.ZERO
	var meets_sea := off < 1.0
	for round_ in 3:
		var n := 24 if round_ == 0 else 8
		var dirs := PackedVector3Array()
		for i in n + 1:
			dirs.append((origin + dir * lerpf(from, to, float(i) / n)).normalized())
		var ground := _surface_at_all(dirs)
		var hit := -1
		for i in n + 1:
			if (origin + dir * lerpf(from, to, float(i) / n)).length_squared() <= ground[i].length_squared():
				hit = i
				break
		if hit < 0:
			return (origin + dir * to).normalized() if meets_sea or round_ > 0 else Vector3.ZERO
		var step := (to - from) / n
		to = from + step * hit
		from = maxf(to - step, 0.0)
	return (origin + dir * to).normalized()


func _planet_m() -> float:
	return float(main.state.get("params", {}).get("radius_km", 6371.0)) * 1000.0


func _surface_at_all(dirs: PackedVector3Array) -> PackedVector3Array:
	var rv: RegionView = main.region_view
	if not main.state.get("has_planet", false):
		return dirs
	var pts: PackedVector3Array = main.sim.surface_points(rv.center if rv else Vector3.UP, rv.radius_km if rv else 0.0,
		dirs, main.globe.exaggeration_now, rv != null and rv.terrain_at(dirs[dirs.size() / 2]))
	return pts if pts.size() == dirs.size() else dirs


# --- Doubles ----------------------------------------------------------------------------
# Vector3 is float32; these keep a unit vector to double precision as three floats.

static func _dvec(v: Vector3) -> PackedFloat64Array:
	return PackedFloat64Array([v.x, v.y, v.z])


static func _vec(a: PackedFloat64Array) -> Vector3:
	return Vector3(a[0], a[1], a[2])


static func _dlen(a: PackedFloat64Array) -> float:
	return sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2])


static func _dscale(a: PackedFloat64Array, k: float) -> PackedFloat64Array:
	return PackedFloat64Array([a[0] * k, a[1] * k, a[2] * k])


static func _dnorm(a: PackedFloat64Array) -> PackedFloat64Array:
	var l := _dlen(a)
	return _dscale(a, 1.0 / l) if l > 0.0 else PackedFloat64Array([0.0, 1.0, 0.0])


static func _ddot(a: PackedFloat64Array, b: PackedFloat64Array) -> float:
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


static func _dcross(a: PackedFloat64Array, b: PackedFloat64Array) -> PackedFloat64Array:
	return PackedFloat64Array([a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]])


static func _dangle(a: PackedFloat64Array, b: PackedFloat64Array) -> float:
	return atan2(_dlen(_dcross(a, b)), _ddot(a, b))


# Rotates `a` about the unit `axis` by `angle` (Rodrigues).
static func _drotate(a: PackedFloat64Array, axis: PackedFloat64Array, angle: float) -> PackedFloat64Array:
	var c := cos(angle)
	var s := sin(angle)
	var kxa := _dcross(axis, a)
	var kda := _ddot(axis, a) * (1.0 - c)
	return _dnorm(PackedFloat64Array([a[0] * c + kxa[0] * s + axis[0] * kda,
		a[1] * c + kxa[1] * s + axis[1] * kda, a[2] * c + kxa[2] * s + axis[2] * kda]))


static func _dslerp(a: PackedFloat64Array, b: PackedFloat64Array, t: float) -> PackedFloat64Array:
	var angle := _dangle(a, b)
	if angle < 1e-15:
		return b.duplicate()
	var axis := _dcross(a, b)
	if _dlen(axis) < 1e-300:
		return b.duplicate()
	return _drotate(a, _dnorm(axis), angle * t)
