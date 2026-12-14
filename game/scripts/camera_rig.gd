# One Continuous Zoom: the one camera, from the whole planet down to a
# village's rooftops. It looks at a point on the ground (`target`) from a
# distance (`dist`, globe radii from that point); everything else follows the
# distance: the tilt (straight down from orbit, toward the horizon near the
# ground), the field of view, the near plane, the relief's exaggeration and how
# low it may come (the homeland's detailed patch lets it come to walking height;
# elsewhere it stops at the globe's own detail). The wheel zooms toward the
# point under the pointer; left-drag slides the ground; right- or middle-drag
# turns the view and, close in, tilts it. "Going to" a place is a flight: up,
# across and down again.
class_name CameraRig
extends Node3D

const MIN_DIST := 0.000018      # about 115 m from the target on Earth
const GLOBE_MIN_DIST := 0.05    # the nearest over the globe's own detail (about 320 km on an Earth)
const MAX_DIST := 5.0           # the whole planet with room around it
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
# The relief's exaggeration: the patch's (12) below EXAG_NEAR, the globe's (30)
# above EXAG_FAR. Everything placed close up stands at the patch's.
const EXAG_NEAR := 0.2
const EXAG_FAR := 0.42
const ZOOM_STEP := 0.86         # one wheel notch
const FOLLOW_RATE := 10.0       # how fast distance and target catch up with a zoom (1/s)
const PAN_PER_PX := 0.0022      # radians of ground per pixel of drag, per globe radius of distance
const PAN_MAX_PER_PX := 0.0063  # from far out
const MAX_LAT := deg_to_rad(87.0)  # the poles: heading is measured from north
const ORBIT_NEAREST := 1.35     # set_view's nearest, from the planet's centre (the old orbit camera's)

var main: Node
var camera: Camera3D
var target := Vector3(0.0, 0.26, 0.97).normalized()  # what the camera looks at (unit vector)
var heading := 0.0              # 0: north is up the screen
var dist := 2.2                 # from the ground point looked at, in globe radii
var tilt_bias := 0.0            # the player's tilt, added to the distance's own
var dragging := false

var _target_dist := 2.2
var _target_goal := target      # where a zoom toward the pointer is taking the target
var _velocity := Vector2.ZERO   # pan inertia, pixels per second
var _last_drag_time := 0
var _fly := {}                  # a flight in progress (fly_to)
var _pivot := Vector3.ZERO
var _pivot_key := ""
var _clear_key := ""
var _clear_r := 0.0
var _exaggeration_sent := -1.0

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
		return tilt_at(dist)


func setup(main_node: Node) -> void:
	main = main_node


func _ready() -> void:
	camera = Camera3D.new()
	camera.name = "Camera"
	camera.fov = 40.0
	camera.near = 0.01
	camera.far = 100.0
	add_child(camera)
	_target_goal = target
	_apply()


# --- The curve: what the distance decides -------------------------------------------

# Straight down from TILT_FLAT_DIST up; toward the horizon near the ground.
static func auto_tilt(d: float) -> float:
	var x := clampf(log(d / TILT_LOW_DIST) / log(TILT_FLAT_DIST / TILT_LOW_DIST), 0.0, 1.0)
	return lerpf(LOW_TILT, MAX_TILT, pow(smoothstep(0.0, 1.0, x), 2.5))


static func tilt_weight(d: float) -> float:
	return 1.0 - smoothstep(TILT_FREE_DIST, TILT_FREE_TOP, d)


func tilt_at(d: float) -> float:
	return clampf(auto_tilt(d) + tilt_bias * tilt_weight(d), MIN_TILT, MAX_TILT)


static func exaggeration_at(d: float) -> float:
	return lerpf(RegionView.EXAGGERATION, Globe.EXAGGERATION, smoothstep(EXAG_NEAR, EXAG_FAR, d))


# A little wider near the ground, as an eye on a hill sees.
static func fov_at(d: float) -> float:
	return lerpf(46.0, 40.0, smoothstep(log(0.004), log(0.1), log(maxf(d, 1e-6))))


# How low the camera may come over a place: walking height over the detailed
# patch, the globe's own detail elsewhere, rising smoothly across the patch's edge.
func min_dist_at(dir: Vector3) -> float:
	var detail := 0.0
	if main and main.region_view:
		detail = main.region_view.detail_at(dir)
	return exp(lerpf(log(GLOBE_MIN_DIST), log(MIN_DIST), detail))


# --- Moving the view -------------------------------------------------------------------

# Left-drag: the ground slides with the pointer, with a glide after.
func drag(relative: Vector2) -> void:
	_stop_flight()
	pan(relative)
	var now := Time.get_ticks_msec()
	var dt := maxf((now - _last_drag_time) / 1000.0, 1.0 / 240.0)
	_last_drag_time = now
	_velocity = _velocity.lerp(relative / dt, 0.5)


func end_drag() -> void:
	if Time.get_ticks_msec() - _last_drag_time > 80:
		_velocity = Vector2.ZERO


# Moves the point looked at over the ground, by a drag of `relative` pixels.
func pan(relative: Vector2) -> void:
	_stop_flight()
	var f := RegionView.frame_at(target)
	var fwd: Vector3 = (f[1] as Vector3) * cos(heading) + (f[2] as Vector3) * sin(heading)
	var right: Vector3 = fwd.cross(f[0])
	var step := minf(dist * PAN_PER_PX, PAN_MAX_PER_PX)
	var axis_move: Vector3 = -right * relative.x + fwd * relative.y
	if axis_move.length() < 1e-9:
		return
	var axis: Vector3 = (f[0] as Vector3).cross(axis_move).normalized()
	var turn_by := axis_move.length() * step
	target = _clamp_lat(target.rotated(axis, turn_by))
	_target_goal = _clamp_lat(_target_goal.rotated(axis, turn_by))


# A held turn key or a right-drag: turns the view about the point looked at,
# and (close in) tilts it.
func orbit(relative: Vector2) -> void:
	_stop_flight()
	heading -= relative.x * 0.005
	var w := tilt_weight(dist)
	if w > 0.02:
		var want := clampf(tilt_at(dist) + relative.y * 0.004, MIN_TILT, MAX_TILT)
		tilt_bias = (want - auto_tilt(dist)) / w


# The wheel: closer (positive steps) or further, toward the point at `toward`
# (a unit vector on the ground; ZERO zooms on the middle of the view).
func zoom(steps: float, toward := Vector3.ZERO) -> void:
	_stop_flight()
	var from := _target_dist
	var lowest := min_dist_at(_target_goal)
	_target_dist = clampf(_target_dist * pow(ZOOM_STEP, steps), minf(lowest, from), MAX_DIST)
	if toward != Vector3.ZERO and _target_dist != from:
		# The point under the pointer stays under it: the target moves toward
		# it in step with the distance (and away from it zooming out).
		var share := 1.0 - _target_dist / from
		if share < 0.0:
			# Going out, less so as the planet comes into view: it ends in the middle.
			share *= 1.0 - smoothstep(0.4, 1.2, _target_dist)
		var a := _target_goal.angle_to(toward)
		if a > 1e-7 and a < 1.2:
			var axis := _target_goal.cross(toward).normalized()
			_target_goal = _clamp_lat(_target_goal.rotated(axis, clampf(a * share, -0.6, 0.6)))


# Instantly: face a direction from yaw and pitch at a distance from the
# planet's centre (no nearer than the orbit camera's 1.35), looking straight
# down (the orbit camera's terms, which the film and the tool runs use).
func set_view(new_yaw: float, new_pitch: float, new_distance: float) -> void:
	var p := clampf(new_pitch, -MAX_LAT, MAX_LAT)
	tilt_bias = 0.0
	frame(Vector3(sin(new_yaw) * cos(p), sin(p), cos(new_yaw) * cos(p)), clampf(new_distance, ORBIT_NEAREST, 1.0 + MAX_DIST) - 1.0, 0.0)


# Instantly: look at `at` from `d` with a heading, and a tilt (radians; NAN
# keeps the distance's own). For scripted shots.
func frame(at: Vector3, d: float, new_heading: float, new_tilt := NAN) -> void:
	_stop_flight()
	target = _clamp_lat(at.normalized())
	_target_goal = target
	dist = clampf(d, MIN_DIST, MAX_DIST)
	_target_dist = dist
	heading = new_heading
	if not is_nan(new_tilt):
		var w := tilt_weight(dist)
		tilt_bias = (clampf(new_tilt, MIN_TILT, MAX_TILT) - auto_tilt(dist)) / w if w > 0.02 else 0.0
	_velocity = Vector2.ZERO
	_apply()
	# A cut: what the distance decides (the close detail, the haze) follows at once.
	if main and main.region_view:
		main.region_view.sync_now()


# Flies to look at a direction from a distance: up, across and down again,
# or a cut with reduced motion. `seconds` < 0 picks a time from the journey.
func fly_to(direction: Vector3, to_dist: float, seconds := -1.0) -> void:
	var to := _clamp_lat(direction.normalized())
	var d1 := clampf(to_dist, minf(min_dist_at(to), _target_dist), MAX_DIST)
	var d0 := dist
	var arc := target.angle_to(to)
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
		return
	_velocity = Vector2.ZERO
	var l0 := log(d0)
	var l1 := log(d1)
	var lp := log(peak)
	_fly = {"from": target, "to": to, "l0": l0, "l1": l1, "lc": 2.0 * lp - 0.5 * (l0 + l1), "t": 0.0, "T": seconds}


func flying() -> bool:
	return not _fly.is_empty()


func _stop_flight() -> void:
	if not _fly.is_empty():
		_fly = {}
		_target_dist = dist
		_target_goal = target


# The orbit camera's glide to face a direction at a distance from the centre.
func focus_on(direction: Vector3, new_distance: float, seconds := -1.0) -> void:
	fly_to(direction, new_distance - 1.0, seconds)


func _clamp_lat(d: Vector3) -> Vector3:
	var lat := asin(clampf(d.y, -1.0, 1.0))
	if absf(lat) <= MAX_LAT:
		return d
	var lon := atan2(d.x, d.z)
	var l := signf(lat) * MAX_LAT
	return Vector3(sin(lon) * cos(l), sin(l), cos(lon) * cos(l))


# --- Each frame ---------------------------------------------------------------------------

func _process(delta: float) -> void:
	if not _fly.is_empty():
		_fly["t"] = float(_fly["t"]) + delta
		var s := clampf(float(_fly["t"]) / float(_fly["T"]), 0.0, 1.0)
		var e := smoothstep(0.0, 1.0, s)
		# Distance on a curve in log space that rises to the peak and comes down;
		# the ground moves most while the camera is high.
		var ld: float = (1.0 - e) * (1.0 - e) * float(_fly["l0"]) + 2.0 * e * (1.0 - e) * float(_fly["lc"]) + e * e * float(_fly["l1"])
		dist = exp(ld)
		_target_dist = dist
		var across := smoothstep(0.0, 1.0, smoothstep(0.0, 1.0, s))
		target = (_fly["from"] as Vector3).slerp(_fly["to"], across).normalized()
		_target_goal = target
		if s >= 1.0:
			_fly = {}
	else:
		if not dragging and _velocity.length() > 1.0:
			var v := _velocity
			pan(v * delta)
			_velocity = v * exp(-4.0 * delta)
		elif not dragging:
			_velocity = Vector2.ZERO
		var k := 1.0 - exp(-FOLLOW_RATE * delta)
		# Panning off the detailed land, the camera rises to the globe's own detail.
		_target_dist = maxf(_target_dist, min_dist_at(target))
		dist = exp(lerpf(log(dist), log(_target_dist), k))
		if target.angle_to(_target_goal) > 1e-7:
			target = target.slerp(_target_goal, k).normalized()
	_apply()


# The ground under a place as it is drawn (the patch's detail over the patch,
# the globe's elsewhere), so the pivot sits on the land it looks at.
func surface_at(dir: Vector3) -> Vector3:
	if main == null or main.sim == null or not main.state.get("has_planet", false):
		return dir
	var rv: RegionView = main.region_view
	var on_patch := rv != null and rv.shown() and rv.detail_at(dir) > 0.01
	var pts: PackedVector3Array = main.sim.surface_points(rv.center if rv else Vector3.UP, rv.radius_km if rv else 0.0,
		PackedVector3Array([dir.normalized()]), main.globe.exaggeration_now, on_patch)
	return pts[0] if pts.size() == 1 else dir.normalized()


func _surface_key(dir: Vector3) -> String:
	var rv: RegionView = main.region_view if main else null
	return "%s|%.3f|%s|%s" % [str(dir), main.globe.exaggeration_now if main else 0.0,
		str(rv.terrain_revision) if rv else "", str(main.state.get("version", 0)) if main and not main.state.get("locked", false) else ""]


func _apply() -> void:
	if camera == null:
		return
	# The relief flattens as the camera comes down to where things stand.
	if main and main.globe:
		var exag := exaggeration_at(dist)
		if absf(exag - _exaggeration_sent) > 0.01:
			_exaggeration_sent = exag
			main.globe.set_exaggeration(exag)
	var f := RegionView.frame_at(target)
	var up: Vector3 = f[0]
	var fwd: Vector3 = (f[1] as Vector3) * cos(heading) + (f[2] as Vector3) * sin(heading)
	var t := tilt_at(dist)
	var pivot := target
	if main:
		var key := _surface_key(target)
		if key != _pivot_key:
			_pivot_key = key
			_pivot = surface_at(target)
		pivot = _pivot
	var back := up * sin(t) - fwd * cos(t)
	var pos := pivot + back * dist
	# Never inside a hill: close to the ground, keep above the land under the camera.
	if main and dist < 0.03:
		var under := pos.normalized()
		var key := "%s|%s" % [str(under.snapped(Vector3.ONE * 1e-5)), _pivot_key]
		if key != _clear_key:
			_clear_key = key
			_clear_r = surface_at(under).length()
		var lowest := _clear_r + MIN_DIST * 0.12
		if pos.length() < lowest:
			pos = under * lowest
			back = (pos - pivot).normalized()
	var cam_up := up * cos(t) + fwd * sin(t)
	var x := cam_up.cross(back)
	if x.length() < 1e-6:
		x = fwd.cross(back)
	x = x.normalized()
	camera.global_transform = Transform3D(Basis(x, back.cross(x).normalized(), back), pos)
	camera.fov = fov_at(dist)
	# Godot rejects frustum planes below its float epsilon. Shorten
	# the far plane down here as well to preserve the inverse projection.
	camera.near = clampf(dist * 0.05, 0.000011, 0.01)
	camera.far = lerpf(2.5, 100.0, smoothstep(0.0002, 0.015, dist))


# Ray from the camera through a screen point, intersected with the globe.
# Returns the unit direction on the sphere, or Vector3.ZERO if it misses.
func pick(screen_pos: Vector2, radius := 1.0) -> Vector3:
	var origin := camera.project_ray_origin(screen_pos)
	var dir := camera.project_ray_normal(screen_pos)
	# At roof height the sea-level sphere can be kilometres behind
	# the point being aimed at. Refine against the drawn terrain.
	if radius == 1.0 and dist < 0.05 and main and main.region_view.close:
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
	var c := origin.dot(origin) - radius * radius
	var disc := b * b - c
	if disc < 0.0:
		return Vector3.ZERO
	var t := -b - sqrt(disc)
	if t < 0.0:
		return Vector3.ZERO
	return (origin + dir * t).normalized()
