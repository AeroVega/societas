# The air over the land close up (assets/shaders/air.gdshader): the sky, its clouds and their shadows,
# haze, mist and weather, in one pass over the picture. This decides what weather hangs over the place
# the camera looks at and hands it to the shaders.
#
# The weather shown is a mood, not simulation state: it follows the climate the core gives the land
# (rain, cold, biome), drifts slowly between fair and grey, and turns to storm where the core has a
# paid rain falling. Nothing reads it back.
class_name AirView
extends MeshInstance3D

const TOP := 0.030              # altitude (globe radii) above which the pass is gone
const FULL := 0.012
const EASE_S := 6.0             # how slowly one weather becomes another
const WIND_KM_S := 0.011        # how fast the clouds cross the land (40 km/h)
const STEPS := [[14, 6], [22, 7], [32, 8]]   # cloud and haze steps by graphics preset

static var _shared_volume: ImageTexture3D   # the globe's clouds are made of it too

var main: Node
var mood := Vector4(0.4, 0.0, 0.0, 0.2)     # cloud cover, storm, dust, mist, as shown
var mix_on := 0.0                          # how much of the pass shows, 0..1
var hold = null                             # a Vector4 that replaces the weather (the capture tools)
var hold_flash := Vector4.ZERO              # a stroke held in place (the capture tools): x and z from the camera (km), its shape, how bright
var dust_from := Vector2(0.8, 0.6)         # the way dust storms come from, in the air frame
var _want := mood
var _mat: ShaderMaterial
var _east := Vector3.ZERO                   # the air frame, carried along with the camera
var _up := Vector3.UP
var _at := Vector2.ZERO                     # the camera over the cloud map (km), the wind's drift included
var _seen_ms := -100000
var _last_s := 0.0
var _flash := 0.0
var _next_flash_s := 4.0
var _flash_at := Vector2.ZERO
var _no_rain := false
var _no_clouds := false


func setup(main_node: Node) -> void:
	main = main_node
	name = "Air"
	var quad := QuadMesh.new()
	quad.size = Vector2(2, 2)
	mesh = quad
	_mat = ShaderMaterial.new()
	_mat.shader = load("res://assets/shaders/air.gdshader")
	_mat.render_priority = -20   # under every other transparent thing
	_mat.set_shader_parameter("cloud_volume", volume())
	material_override = _mat
	extra_cull_margin = 16384.0
	cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	visible = false


# The 3D noise from its sheet of slices (assets/art/src/sky_noise.py).
static func volume() -> ImageTexture3D:
	if _shared_volume != null:
		return _shared_volume
	const SIDE := 96
	const ACROSS := 12
	var sheet: Image = (load("res://assets/art/sky/cloud_volume.png") as Texture2D).get_image()
	if sheet.is_compressed():
		sheet.decompress()
	sheet.convert(Image.FORMAT_RG8)
	var slices: Array[Image] = []
	for z in SIDE:
		slices.append(sheet.get_region(Rect2i((z % ACROSS) * SIDE, (z / ACROSS) * SIDE, SIDE, SIDE)))
	var tex := ImageTexture3D.new()
	tex.create(Image.FORMAT_RG8, SIDE, SIDE, SIDE, false, slices)
	_shared_volume = tex
	return tex


# The same clouds in the same place, for matched pictures.
func hold_still(weather, place := Vector2.ZERO) -> void:
	hold = weather
	_east = Vector3.ZERO
	_at = place
	if weather != null:
		mood = weather


# Where the clouds hang and what weather shows, to put back in another run (ViewLine):
# x, y, how far the air frame is turned from north (degrees), and the mood.
func pose() -> PackedFloat64Array:
	var turn := 0.0
	if _east != Vector3.ZERO:
		var f := RegionView.frame_at(_up)
		turn = rad_to_deg(atan2(_east.dot(f[1]), _east.dot(f[2])))
	return PackedFloat64Array([_at.x, _at.y, turn, mood.x, mood.y, mood.z, mood.w])


func take_pose(p: PackedFloat64Array) -> void:
	_up = main.rig.eye().normalized()
	var f := RegionView.frame_at(_up)
	_east = (f[2] as Vector3) * cos(deg_to_rad(p[2])) + (f[1] as Vector3) * sin(deg_to_rad(p[2]))
	_at = Vector2(p[0], p[1])
	mood = Vector4(p[3], p[4], p[5], p[6])
	_want = mood


# The playtester's layer switches (LayerSwitches): rain and storm, and the clouds, are drawn within this pass.
func leave_out(rain: bool, clouds: bool) -> void:
	_no_rain = rain
	_no_clouds = clouds


func _exit_tree() -> void:
	RenderingServer.global_shader_parameter_set("u_air_on", 0.0)


func update(sun: Vector3, day_night: float, altitude: float) -> void:
	var on := (1.0 - smoothstep(FULL, TOP, altitude)) if (main.globe and main.globe.overlay == 0 and day_night > 0.5
		and main.region_view and main.region_view._shown) else 0.0
	visible = on > 0.003
	mix_on = on
	RenderingServer.global_shader_parameter_set("u_air_on", on)
	if main.globe:
		main.globe.set_air(on)
	if not visible:
		return
	var km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var eye: Vector3 = main.rig.eye()
	_carry(eye.normalized(), km)
	var now := Time.get_ticks_msec() / 1000.0
	var delta := minf(now - _last_s, 0.1)
	_last_s = now
	var moving: bool = not Game.settings.reduce_motion and not main.state.get("paused", false)
	if moving:
		_at.x += WIND_KM_S * delta
	if Time.get_ticks_msec() - _seen_ms > 700:
		_seen_ms = Time.get_ticks_msec()
		_want = _weather()
	if hold != null:
		mood = hold
	else:
		mood = mood.lerp(_want, 1.0 - exp(-delta * 3.0 / EASE_S))
	var ground: float = main.rig._pivot_shown
	var height := (eye.length() - ground) * km
	RenderingServer.global_shader_parameter_set("u_air_e", _east)
	RenderingServer.global_shader_parameter_set("u_air_n", _up.cross(_east))
	RenderingServer.global_shader_parameter_set("u_air_at", Vector3(_at.x, height, _at.y))
	# Looked across from high up, fair-weather clouds and their shadows crowd together like frost: only
	# a camera that looks down on them, or comes down among them, sees them. (A flight through the ages
	# crosses that height at speed, where they would draw as a weave: there they gather lower down.)
	var over := (smoothstep(2.0, 5.5, height) if main.journey.playing else smoothstep(14.0, 30.0, height)) * (1.0 - smoothstep(deg_to_rad(26.0), deg_to_rad(40.0), main.rig.tilt))
	RenderingServer.global_shader_parameter_set("u_air_mood", Vector4(0.0 if _no_clouds else mood.x * (1.0 - over), 0.0 if _no_rain else mood.y, mood.z, mood.w))
	_mat.set_shader_parameter("sun_ws", sun)
	_mat.set_shader_parameter("aurora", _aurora())
	_mat.set_shader_parameter("dust_from", dust_from)
	_mat.set_shader_parameter("planet_km", km)
	_mat.set_shader_parameter("relief_km", clampf(main.rig.dist * km * 0.030, 0.035, 2.0))
	var steps: Array = STEPS[GraphicsQuality.level()]
	var csteps: int = int(steps[0])
	if height > 5.5:
		csteps = maxi(14, int(round(lerpf(float(csteps), 18.0, smoothstep(5.5, 25.0, height)))))
	_mat.set_shader_parameter("cloud_steps", csteps)
	_mat.set_shader_parameter("air_steps", steps[1])
	_lightning(delta if moving else 0.0)


# Turns the frame with the ground as the camera travels, so the clouds slide by without swinging round.
func _carry(up: Vector3, km: float) -> void:
	if _east == Vector3.ZERO:
		var f := RegionView.frame_at(up)
		_east = f[2]
		_up = up
		return
	var step := up - _up
	var north := _up.cross(_east)
	_at += Vector2(step.dot(_east), step.dot(north)) * km
	_up = up
	_east = (_east - up * _east.dot(up)).normalized()


func _weather() -> Vector4:
	var place: Vector3 = main.rig.target
	var info: Dictionary = main.sim.cell_info(main.sim.cell_at(place))
	var rain := float(info.get("annual_precipitation_mm", 800.0))
	var warm := float(info.get("annual_temperature_c", 12.0))
	var dry := 1.0 - smoothstep(120.0, 460.0, rain)
	# Fronts come and go over some minutes, and from one region to the next.
	var t := 0.0 if Game.settings.reduce_motion else float(main.flow_time) / 95.0
	var front := 0.5 + 0.5 * sin(t + place.x * 41.0 + place.y * 23.0) * sin(t * 0.37 + place.z * 31.0 + 1.3)
	var cover := lerpf(0.30, 0.62, smoothstep(150.0, 1700.0, rain)) + 0.30 * (front - 0.5) - 0.16 * dry
	var mist := lerpf(0.10, 0.42, smoothstep(400.0, 1900.0, rain)) * lerpf(1.25, 0.7, smoothstep(4.0, 24.0, warm)) * lerpf(0.6, 1.3, front)
	var dust := dry * smoothstep(8.0, 22.0, warm) * lerpf(0.10, 0.75, smoothstep(0.45, 0.95, front))
	var storm := smoothstep(0.93, 0.995, front) * smoothstep(700.0, 1500.0, rain) * 0.75
	for e in main.state.get("society", {}).get("events", []):
		if float(e.get("rain_mm", 0.0)) > 0.0:
			var reach: float = SimCore.society_rules()["rain_radius_km"] / float(main.state.params.radius_km)
			var near := 1.0 - smoothstep(reach * 0.6, reach * 1.25, place.angle_to(e["direction"]))
			storm = maxf(storm, near * smoothstep(0.05, 0.5, float(e.get("clouds", 0.0))))
	return Vector4(clampf(lerpf(cover, 1.0, storm), 0.0, 1.0), storm, dust * (1.0 - storm), mist * (1.0 - 0.8 * dry))


# The lights in the winter sky: every clear night toward the poles, and now and then a faint one far
# from them, for whoever happens to be looking.
func _aurora() -> float:
	var lat := absf(main.rig.target.y)
	var pulse := 0.65 + 0.35 * sin(float(main.flow_time) * 0.021 + main.rig.target.x * 5.0)
	var rare := smoothstep(0.86, 0.99, sin(float(main.flow_time) * 0.0037 + main.rig.target.z * 9.0)) * smoothstep(0.45, 0.70, lat) * 0.5
	return maxf(smoothstep(0.76, 0.90, lat) * pulse, rare)


# Lightning under a storm: a flash or two within the cloud, every few seconds. None with Reduce flashes.
func _lightning(delta: float) -> void:
	if mood.y > 0.45 and delta > 0.0 and not Game.settings.reduce_flashes:
		_next_flash_s -= delta
		if _next_flash_s <= 0.0:
			_next_flash_s = randf_range(0.09, 0.2) if randf() < 0.45 else randf_range(2.5, 9.0) / mood.y
			_flash = randf_range(0.6, 1.0)
			# Most strokes fall where the player is looking.
			var ahead: Vector3 = main.rig.target - main.rig.eye()
			var way := Vector2(ahead.dot(_east), ahead.dot(_up.cross(_east))).angle() + randf_range(-0.9, 0.9)
			_flash_at = Vector2.from_angle(way) * randf_range(2.0, 12.0)
	_flash *= exp(-delta * 7.0)
	if hold_flash != Vector4.ZERO:
		_mat.set_shader_parameter("flash", hold_flash)
		return
	_mat.set_shader_parameter("flash", Vector4(_flash_at.x, _flash_at.y, fposmod(_flash_at.x * 0.731, 1.0), _flash if _flash > 0.01 else 0.0))
