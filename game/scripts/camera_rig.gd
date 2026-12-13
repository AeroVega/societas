# Orbit camera around the globe: drag to spin, scroll to zoom, with inertia
# and zoom limits. Distances are in globe radii.
class_name CameraRig
extends Node3D

const MIN_DISTANCE := 1.35
const MAX_DISTANCE := 6.0
const MAX_PITCH := deg_to_rad(85.0)

var yaw := 0.0
var pitch := deg_to_rad(15.0)
var distance := 3.2
var target_distance := 3.2
var dragging := false
var camera: Camera3D

var _velocity := Vector2.ZERO  # radians per second (yaw, pitch)
var _last_drag_time := 0


func _ready() -> void:
	camera = Camera3D.new()
	camera.name = "Camera"
	camera.fov = 40.0
	camera.near = 0.01
	camera.far = 100.0
	add_child(camera)
	_apply()


# Rotation per pixel shrinks as the camera nears the surface.
func _drag_scale() -> float:
	return 0.0045 * clampf((distance - 1.0) / 2.2, 0.08, 1.4)


func drag(relative: Vector2) -> void:
	var delta := Vector2(-relative.x, relative.y) * _drag_scale()
	yaw += delta.x
	pitch = clampf(pitch + delta.y, -MAX_PITCH, MAX_PITCH)
	# Track velocity for inertia when the drag ends.
	var now := Time.get_ticks_msec()
	var dt := maxf((now - _last_drag_time) / 1000.0, 1.0 / 240.0)
	_last_drag_time = now
	_velocity = _velocity.lerp(delta / dt, 0.5)
	_apply()


# A held camera key: turns the globe as a drag would, with no glide after.
func turn(relative: Vector2) -> void:
	yaw -= relative.x * _drag_scale()
	pitch = clampf(pitch + relative.y * _drag_scale(), -MAX_PITCH, MAX_PITCH)
	_velocity = Vector2.ZERO
	_apply()


func end_drag() -> void:
	if Time.get_ticks_msec() - _last_drag_time > 80:
		_velocity = Vector2.ZERO


func zoom(steps: float) -> void:
	target_distance = clampf(target_distance * pow(0.88, steps), MIN_DISTANCE, MAX_DISTANCE)


func set_view(new_yaw: float, new_pitch: float, new_distance: float) -> void:
	yaw = new_yaw
	pitch = clampf(new_pitch, -MAX_PITCH, MAX_PITCH)
	distance = clampf(new_distance, MIN_DISTANCE, MAX_DISTANCE)
	target_distance = distance
	_velocity = Vector2.ZERO
	_apply()


# Glides the view to face a direction on the globe (a unit vector), taking
# the short way round.
func focus_on(direction: Vector3, new_distance: float, seconds := 1.4) -> void:
	var d := direction.normalized()
	var to_yaw := atan2(d.x, d.z)
	to_yaw = yaw + wrapf(to_yaw - yaw, -PI, PI)
	var to_pitch := clampf(asin(clampf(d.y, -1.0, 1.0)), -MAX_PITCH, MAX_PITCH)
	_velocity = Vector2.ZERO
	var tw := create_tween().set_parallel().set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
	tw.tween_property(self, "yaw", to_yaw, seconds)
	tw.tween_property(self, "pitch", to_pitch, seconds)
	tw.tween_property(self, "target_distance", clampf(new_distance, MIN_DISTANCE, MAX_DISTANCE), seconds)


func _process(delta: float) -> void:
	if not dragging and _velocity.length() > 1e-4:
		yaw += _velocity.x * delta
		pitch = clampf(pitch + _velocity.y * delta, -MAX_PITCH, MAX_PITCH)
		_velocity *= exp(-4.0 * delta)
	distance = lerpf(distance, target_distance, 1.0 - exp(-10.0 * delta))
	_apply()


func _apply() -> void:
	basis = Basis.from_euler(Vector3(-pitch, yaw, 0.0))
	if camera:
		camera.position = Vector3(0, 0, distance)


# Ray from the camera through a screen point, intersected with the globe.
# Returns the unit direction on the sphere, or Vector3.ZERO if it misses.
func pick(screen_pos: Vector2, radius := 1.0) -> Vector3:
	var origin := camera.project_ray_origin(screen_pos)
	var dir := camera.project_ray_normal(screen_pos)
	var b := origin.dot(dir)
	var c := origin.dot(origin) - radius * radius
	var disc := b * b - c
	if disc < 0.0:
		return Vector3.ZERO
	var t := -b - sqrt(disc)
	if t < 0.0:
		return Vector3.ZERO
	return (origin + dir * t).normalized()
