# The air over the land close up (assets/shaders/air.gdshader): the sky, its clouds and their shadows,
# haze, mist and weather, in one pass over the picture. This decides what weather hangs over the place
# the camera looks at and hands it to the shaders.
#
# The weather shown is a mood, not simulation state: it follows the climate the core gives the land
# (rain, cold, biome) and drifts slowly between fair and grey. A cast has a place: its weather is
# drawn over the land it reaches, with an edge (LOOKS), and a drought dries the air over its own.
# The cloud opens round the pointer, the place looked at and the place whose page is open, and none
# of a cast shows from high altitude (WEATHER_KM); weather_marks.gd marks it on the map there.
# Nothing reads any of it back.
class_name AirView
extends MeshInstance3D

const TOP := 0.030              # altitude (globe radii) above which the pass is gone
const FULL := 0.012
const EASE_S := 6.0             # how slowly one weather becomes another
const WIND_KM_S := 0.011        # how fast the clouds cross the land (40 km/h)
const STEPS := [[14, 6], [22, 7], [32, 8]]   # cloud and haze steps by graphics preset

# Over these heights of the camera (km) a cast's weather fades out as it climbs. The cloud shell and the
# air pass's own fade both lie above, so neither ever shows a cast.
const WEATHER_KM := Vector2(26.0, 60.0)
# What each cast looks like, by the core's weather tool: the cloud over it (0..1, or below 0 to leave the
# land's own), its rain, dust, mist, and how much warmer or colder its light is.
const LOOKS := [
	{"cloud": 0.80, "rain": 0.85},                       # rain: showers with gaps between them
	{"cloud": 0.0, "warm": 0.35, "clear": 1.0},          # clear skies: not a cloud
	{"cloud": 0.18, "mist": 0.45, "warm": 0.8},          # early thaw: a low gold light, and the ground steams
	{"cloud": 0.45, "mist": 1.0, "warm": -0.35},         # sea mist: banks in the low ground, no storm
	{"cloud": 0.97, "rain": 1.0, "warm": 0.1},           # monsoon: a whole dark sky of it
	{"cloud": 0.62, "rain": 0.34},                       # a wet decade: passing showers
	{"cloud": 0.06, "dust": 0.30, "warm": 0.55, "clear": 0.5},   # a dry decade
	{"cloud": -1.0, "warm": 0.75},                       # a warm decade
	{"cloud": 0.50, "mist": 0.28, "warm": -0.85},        # a cold decade: pale, low cloud
]
const DOWNWIND_WET := {"cloud": 0.62, "rain": 0.35}      # where the rain held back elsewhere falls
const DOWNWIND_DRY := {"cloud": 0.12, "clear": 0.4, "warm": 0.2}
const DROUGHT := {"cloud": 0.05, "dust": 0.36, "warm": 0.6, "clear": 0.3}
const PLAIN := {"cloud": -1.0}
const AREA_FAR := 1.9            # how many of its radii away a cast can still be seen from

static var _shared_volume: ImageTexture3D   # the globe's clouds are made of it too

var main: Node
var mood := Vector4(0.4, 0.0, 0.0, 0.2)     # cloud cover, storm, dust, mist, as shown
var mix_on := 0.0                          # how much of the pass shows, 0..1
var hold = null                             # a Vector4 that replaces the weather (the capture tools)
var hold_flash := Vector4.ZERO              # a stroke held in place (the capture tools): x and z from the camera (km), its shape, how bright
var film_step := -1.0                       # 0 or more: seconds this frame moves the weather on, even while time is paused (the capture tools)
var dust_from := Vector2(0.8, 0.6)         # the way dust storms come from, in the air frame
var _want := mood
var _plain := mood                          # the land's own weather, without any cast's: all that shows from high up
var _want_plain := mood
var _mat: ShaderMaterial
var _east := Vector3.ZERO                   # the air frame, carried along with the camera
var _up := Vector3.UP
var _at := Vector2.ZERO                     # the camera over the cloud map (km), the wind's drift included
var _seen_ms := -100000
var _last_s := 0.0
var _height := 1000.0                       # the camera's, over the ground it looks at (km)
var _flash := 0.0
var _next_flash_s := 4.0
var _flash_at := Vector2.ZERO
var _no_rain := false
var _no_clouds := false
var rain := RainView.new()
var warm := 0.0                             # how much warmer (or colder, below 0) the light is than the season's
var clear := 0.0                            # how much clearer the air
var _warm := 0.0                            # both before the fade with height
var _clear := 0.0
var _want_warm := 0.0
var _want_clear := 0.0
var _own_rain := 0.0                        # rain that is no cast's: the land's own storms
var _want_own := 0.0
var _area := {}                             # the cast or drought drawn: key, dir, radius_km, look, on
var _want_area := {}
var _area_on := 0.0
var _page := [-1, 0, Vector3.ZERO]
var _open := [0.0, 0.0, 0.0]                # how far the weather has opened round the view's middle, the pointer, the page's place
var _open_at := [Vector3.ZERO, Vector3.ZERO, Vector3.ZERO]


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
	rain.top_level = true
	add_child(rain)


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


# The weather as it will be once it has settled, at once: for pictures, and after a cut to another place.
func settle() -> void:
	_want = _weather()
	mood = _want
	_plain = _want_plain
	_warm = _want_warm
	_clear = _want_clear
	_own_rain = _want_own
	_area = _want_area
	_area_on = float(_area.get("on", 0.0))
	_seen_ms = Time.get_ticks_msec()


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
	settle()
	mood = Vector4(p[3], p[4], p[5], p[6])
	_want = mood


# The playtester's layer switches (LayerSwitches): rain and storm, and the clouds, are drawn within this pass.
func leave_out(rain: bool, clouds: bool) -> void:
	_no_rain = rain
	_no_clouds = clouds


func _exit_tree() -> void:
	RenderingServer.global_shader_parameter_set("u_air_on", 0.0)


# How much of the light a storm takes from the whole picture: all of it from under its cloud, little from above.
func gloom() -> float:
	return mood.y * weather_on() * (1.0 - 0.72 * smoothstep(4.0, 16.0, _height))


func weather_on() -> float:
	return 1.0 - smoothstep(log(WEATHER_KM.x), log(WEATHER_KM.y), log(maxf(_height, 0.01)))


func update(sun: Vector3, day_night: float, altitude: float) -> void:
	var km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var eye: Vector3 = main.rig.eye()
	var ground: float = main.rig._pivot_shown
	_height = maxf((eye.length() - ground) * km, 0.0)
	RenderingServer.global_shader_parameter_set("u_weather_on", 0.0 if _no_rain else weather_on())
	var on := (1.0 - smoothstep(FULL, TOP, altitude)) if (main.globe and main.globe.overlay == 0 and day_night > 0.5
		and main.region_view and main.region_view._shown) else 0.0
	visible = on > 0.003
	mix_on = on
	RenderingServer.global_shader_parameter_set("u_air_on", on)
	if main.globe:
		main.globe.set_air(on)
	if not visible:
		return
	_carry(eye.normalized(), km)
	var now := Time.get_ticks_msec() / 1000.0
	var delta := minf(now - _last_s, 0.1)
	_last_s = now
	var moving: bool = not Game.settings.reduce_motion and not main.state.get("paused", false)
	if film_step >= 0.0:
		delta = film_step
		moving = true
	if moving:
		_at.x += WIND_KM_S * delta
	if Time.get_ticks_msec() - _seen_ms > 700:
		_seen_ms = Time.get_ticks_msec()
		_want = _weather()
	var ease := 1.0 - exp(-delta * 3.0 / EASE_S)
	if hold != null:
		mood = hold
		_plain = mood
		_own_rain = mood.y
		_area_on = 0.0
	else:
		mood = mood.lerp(_want, ease)
		_plain = _plain.lerp(_want_plain, ease)
		_warm = lerpf(_warm, _want_warm, ease)
		_clear = lerpf(_clear, _want_clear, ease)
		_own_rain = lerpf(_own_rain, _want_own, ease)
		# One area is drawn at a time: another waits until the last has gone.
		var same: bool = _area.get("key", "") == _want_area.get("key", "")
		_area_on = lerpf(_area_on, float(_want_area.get("on", 0.0)) if same else 0.0, ease if same else 1.0 - exp(-delta * 2.0))
		if same or _area_on < 0.02:
			_area = _want_area
	var height := _height
	RenderingServer.global_shader_parameter_set("u_air_e", _east)
	RenderingServer.global_shader_parameter_set("u_air_n", _up.cross(_east))
	RenderingServer.global_shader_parameter_set("u_air_at", Vector3(_at.x, height, _at.y))
	# Looked across from high up, fair-weather clouds and their shadows crowd together like frost: only
	# a camera that looks down on them, or comes down among them, sees them. (A flight through the ages
	# crosses that height at speed, where they would draw as a weave: there they gather lower down.)
	var seen := weather_on()
	var air := _plain.lerp(mood, seen)
	air.w = minf(air.w, lerpf(1.0, 0.36, smoothstep(5.0, 16.0, _height)))   # looked down on, mist lies in the low ground and does not veil the land
	warm = _warm * seen
	clear = _clear * seen
	var over := (smoothstep(2.0, 5.5, height) if main.journey.playing else smoothstep(14.0, 30.0, height)) * (1.0 - smoothstep(deg_to_rad(26.0), deg_to_rad(40.0), main.rig.tilt))
	RenderingServer.global_shader_parameter_set("u_air_mood", Vector4(0.0 if _no_clouds else air.x * (1.0 - over), 0.0 if _no_rain else mood.y * seen, air.z, air.w))
	var look: Dictionary = _area.get("look", PLAIN)
	var off := Vector2.ZERO
	if not _area.is_empty():
		var there: Vector3 = _area["dir"]
		var flat := there - _up * there.dot(_up)
		off = Vector2(flat.dot(_east), flat.dot(_up.cross(_east))).normalized() * _up.angle_to(there) * km
	var cloudy: float = look["cloud"]
	RenderingServer.global_shader_parameter_set("u_air_area", Vector4(off.x, off.y, maxf(float(_area.get("radius_km", 1.0)), 1.0),
		0.0 if _no_clouds or cloudy < 0.0 else _area_on * seen))
	RenderingServer.global_shader_parameter_set("u_air_look", Vector4(maxf(cloudy, 0.0), 0.0 if _no_rain else float(look.get("rain", 0.0)),
		0.0 if _no_rain else _own_rain * seen, 0.0))
	_open_up(eye, seen)
	var day := smoothstep(-0.14, 0.12, main.rig.target.dot(sun)) if day_night > 0.5 else 1.0
	rain.update(main.rig, km, _east, _up, 0.0 if _no_rain else smoothstep(0.12, 0.9, mood.y) * on, Color(0.52, 0.58, 0.65) * lerpf(0.16, 1.0, day), delta if moving else 0.0)
	_mat.set_shader_parameter("warm", warm)
	_mat.set_shader_parameter("clear", clear)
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
	_want_own = storm
	_want_plain = Vector4(clampf(maxf(cover, 0.75 * storm), 0.0, 1.0), storm, dust * (1.0 - storm), mist * (1.0 - 0.8 * dry))
	_want_warm = 0.0
	_want_clear = 0.0
	_want_area = {}
	var nearest := 0.0
	for a in _areas():
		var look: Dictionary = a["look"]
		var far := place.angle_to(a["dir"]) * float(main.state.params.radius_km) / float(a["radius_km"])
		var here: float = float(a["on"]) * (1.0 - smoothstep(0.62, 1.0, far))
		if look["cloud"] >= 0.0:
			cover = lerpf(cover, look["cloud"], here)
		var wet: float = look.get("rain", 0.0)
		storm = maxf(storm * (1.0 - here * float(look.get("clear", 0.0))), wet * here)
		_want_own *= 1.0 - here * float(look.get("clear", 0.0))
		dust = lerpf(dust, maxf(dust, float(look.get("dust", 0.0))), here)
		mist = lerpf(mist, float(look["mist"]), here) if look.has("mist") else mist * (1.0 - 0.6 * here * float(look.get("clear", 0.0)))
		_want_warm = lerpf(_want_warm, float(look.get("warm", 0.0)), here)
		_want_clear = maxf(_want_clear, here * float(look.get("clear", 0.0)))
		# The one whose edge or cloud the view would show most of; the player's own before its echo or a drought.
		var counts: float = float(a["on"]) * (1.0 - smoothstep(1.0, AREA_FAR, far)) * float(a["first"])
		if look["cloud"] >= 0.0 and counts > nearest:
			nearest = counts
			_want_area = a
	return Vector4(clampf(maxf(cover, 0.75 * _want_own), 0.0, 1.0), storm, dust * (1.0 - storm), mist * (1.0 - 0.8 * dry * (1.0 - _want_clear)))


# Everything with a place in the air now: {key, dir, radius_km, look, on 0..1, first}.
func _areas() -> Array:
	var out := []
	var society: Dictionary = main.state.get("society", {})
	for e in society.get("events", []):
		var look: Dictionary = LOOKS[clampi(int(e["tool"]), 0, LOOKS.size() - 1)]
		if not e["player"]:
			if float(e["rain_mm"]) <= 0.0 and float(e["hold_share"]) == 0.0:
				continue
			look = DOWNWIND_WET if float(e["rain_mm"]) > 0.0 else DOWNWIND_DRY
		if float(e["shown"]) > 0.0:
			out.append({"key": "cast %d" % int(e["id"]), "dir": e["direction"], "radius_km": e["radius_km"], "look": look, "on": float(e["shown"]),
				"first": 1.0 if e["player"] else 0.4})
	for p in society.get("problems", []):
		if String(p["kind_name"]) == "drought" and int(p["stage"]) in [1, 2]:
			out.append({"key": "drought %d" % int(p["id"]), "dir": p["direction"], "radius_km": maxf(float(p["radius_km"]) * 1.4, 60.0), "look": DROUGHT,
				"on": 1.0 if int(p["stage"]) == 2 else 0.7, "first": 0.3})
	return out


# The cloud opens round what the player looks at, so a storm never hides the place it falls on.
func _open_up(eye: Vector3, seen: float) -> void:
	var weather := maxf(_area_on * float(_area.get("look", {}).get("rain", 0.0) > 0.0), _own_rain) * seen
	weather *= smoothstep(4.0, 9.0, _height)      # from under the cloud nothing stands before the land
	if weather <= 0.01:
		_mat.set_shader_parameter("clearing_on", Vector3.ZERO)
		return
	var places := [main.rig.target * main.rig._pivot_shown, Vector3.ZERO, Vector3.ZERO]
	if main._pointer_on_map() and main.is_inside_tree() and main.ui.visible:
		places[1] = main.pick(main.get_viewport().get_mouse_position())
	places[2] = main.weather_target if main.weather_target != Vector3.ZERO else _page_place()
	var reach := [0.30, 0.13, 0.16]        # in radians of the view: a fair part of it round the middle, less round the pointer
	var ways := PackedVector4Array()
	var on := Vector3.ZERO
	var rate := 1.0 - exp(-get_process_delta_time() * 5.0)
	for i in 3:
		var there: bool = places[i] != Vector3.ZERO
		if there:
			_open_at[i] = places[i] if _open[i] < 0.02 or i != 1 else (_open_at[i] as Vector3).lerp(places[i], rate)
		_open[i] = lerpf(_open[i], 1.0 if there else 0.0, rate if i > 0 else 1.0)
		var d := (_open_at[i] as Vector3) - eye
		var w := d.normalized()
		ways.append(Vector4(w.dot(_east), w.dot(_up), w.dot(_up.cross(_east)), reach[i]))
		on[i] = _open[i] * weather * (0.85 if i == 0 else 1.0)
	_mat.set_shader_parameter("clearing", ways)
	_mat.set_shader_parameter("clearing_on", on)


# Where the settlement whose page is open stands, looked up again now and then: it may move.
func _page_place() -> Vector3:
	var id: int = main.ui.shell.place_shown() if main.ui.visible else -1
	if id < 0:
		_page = [-1, 0, Vector3.ZERO]
	elif _page[0] != id or Time.get_ticks_msec() - int(_page[1]) > 1000:
		var g: Dictionary = main.sim.get_group(id)
		_page = [id, Time.get_ticks_msec(), Vector3.ZERO if g.is_empty() else main.society_view.village_site(g)]
	return _page[2]


# The lights in the winter sky: every clear night toward the poles, and now and then a faint one far
# from them, for whoever happens to be looking.
func _aurora() -> float:
	var lat := absf(main.rig.target.y)
	var pulse := 0.65 + 0.35 * sin(float(main.flow_time) * 0.021 + main.rig.target.x * 5.0)
	var rare := smoothstep(0.86, 0.99, sin(float(main.flow_time) * 0.0037 + main.rig.target.z * 9.0)) * smoothstep(0.45, 0.70, lat) * 0.5
	return maxf(smoothstep(0.76, 0.90, lat) * pulse, rare)


# Lightning under a storm: a flash or two within the cloud, every few seconds. None with Reduce flashes.
func _lightning(delta: float) -> void:
	if mood.y * weather_on() > 0.45 and delta > 0.0 and not Game.settings.reduce_flashes:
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
