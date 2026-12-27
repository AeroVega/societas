# The air over the land close up (assets/shaders/air.gdshader): the sky, its clouds and their shadows,
# haze, mist and weather, in one pass over the picture. This decides what weather hangs over the place
# the camera looks at and hands it to the shaders.
#
# The weather is the storms that are really there (WeatherView): the same ones the cloud shell shows from
# orbit. Between them the climate the core gives the land sets the sky's fair-weather cover and mist. The
# mood below is what the storms do where the camera looks; where cloud, rain and shade lie round it comes
# from a small picture of the storm tables (air_field.gdshader), so a storm keeps its place and its edge.
# A cast has a place too: its weather is drawn over the land it reaches, with an edge (LOOKS), in place of
# the storm it is in the tables, and a drought dries the air over its own.
# The cloud opens round the pointer, the place looked at and the place whose page is open, and none
# of a cast shows from high altitude (WEATHER_KM); weather_marks.gd marks it on the map there.
# Nothing reads any of it back.
class_name AirView
extends MeshInstance3D

const TOP := 0.030              # altitude (globe radii) above which the pass is gone
const FULL := 0.012
const EASE_S := 6.0             # how slowly one weather becomes another
const WIND_KM_S := 0.011        # how fast the clouds cross the land in a fresh wind (40 km/h)
const WIND_MS := 10.0           # that wind, m/s
const WIND_MOST := 3.0          # and no more than this many times as fast
const HARDEST_MM_H := 20.0      # this much rain an hour and more is drawn and heard as the hardest
const FIELD_PX := 96           # the picture of the storms round the view
const FIELD_HALF_KM := Vector2(150.0, 700.0)   # how far it reaches from its middle, the least and the most
const SHELL_GIVES_KM := Vector2(13.0, 30.0)   # over these heights the cloud shell gives way to the air pass's clouds
const SHELL_KM := Vector2(3.5, 102.0)          # how high over the ground the cloud shell comes down with the camera
const FALL_MS := 8.0              # how fast a raindrop falls: the wind against it says how far it slants
const LEAN_MOST := 2.14           # 65 degrees from the upright
const GALE_MS := Vector2(11.0, 24.0)   # over these winds rain turns into a gale: gusts, spray and torn cloud
const SHELL_PER_KM := 0.15      # its height for each kilometre of the camera's
const STEPS := [[14, 6], [22, 7], [32, 8]]   # cloud and haze steps by graphics preset

# Over these heights of the camera (km) a cast's weather fades out as it climbs. The cloud shell and the
# air pass's own fade both lie above, so neither ever shows a cast.
const WEATHER_KM := Vector2(26.0, 60.0)
# What each cast looks like, by the core's weather tool: the cloud over it (0..1, or below 0 to leave the
# land's own), its rain, dust, mist, and how much warmer or colder its light is.
const LOOKS := [
	{"cloud": 0.80, "rain": 0.85},                       # rain: showers with gaps between them
	{"cloud": -1.0, "warm": 0.35, "clear": 1.0, "held": true},  # clear skies: the storms' tables part the cloud and rain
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
var _field: SubViewport
var _field_mat: ShaderMaterial
var _wind := Vector2(-1.0, 0.0)             # the wind over the land looked at (east, north), km of cloud a second
var _want_wind := Vector2(-1.0, 0.0) * WIND_KM_S
var _near_rain := 0.0                       # the hardest rain anywhere round the view (0..1)
var _fair := 0.4                            # the land's cover between storms
var _want_fair := 0.4
var _bolts := 0.0                           # how much lightning the storm looked at has
var _want_bolts := 0.0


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
	_field = SubViewport.new()
	_field.size = Vector2i(FIELD_PX, FIELD_PX)
	_field.disable_3d = true
	_field.transparent_bg = true
	_field.render_target_update_mode = SubViewport.UPDATE_DISABLED
	var sheet := ColorRect.new()
	sheet.size = Vector2(FIELD_PX, FIELD_PX)
	_field_mat = ShaderMaterial.new()
	_field_mat.shader = load("res://assets/shaders/air_field.gdshader")
	_field_mat.set_shader_parameter("cloud_volume", volume())
	sheet.material = _field_mat
	_field.add_child(sheet)
	add_child(_field)
	_mat.set_shader_parameter("air_field", _field.get_texture())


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
	_fair = _want_fair
	_bolts = _want_bolts
	_wind = _want_wind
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


# How much of the sky the cloud shell still draws, 1 from high up.
func shell_share() -> float:
	return 1.0 - (1.0 - smoothstep(log(SHELL_GIVES_KM.x), log(SHELL_GIVES_KM.y), log(maxf(_height, 0.01)))) * mix_on


func update(sun: Vector3, day_night: float, altitude: float) -> void:
	var km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var eye: Vector3 = main.rig.eye()
	var ground: float = main.rig._pivot_shown
	_height = maxf((eye.length() - ground) * km, 0.0)
	RenderingServer.global_shader_parameter_set("u_weather_on", 0.0 if _no_rain else weather_on())
	var on := (1.0 - smoothstep(FULL, TOP, altitude)) if (main.globe and main.globe.overlay == 0 and day_night > 0.5
		and not main.globe.showing_map() and main.region_view and main.region_view._shown) else 0.0
	visible = on > 0.003
	mix_on = on
	RenderingServer.global_shader_parameter_set("u_air_on", on)
	if main.globe:
		main.globe.set_air(on)
		_hand_over(eye, ground, km)
	if not visible:
		_field.render_target_update_mode = SubViewport.UPDATE_DISABLED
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
		# (The camera goes against the cloud map, so the clouds go with the wind.)
		_at -= Vector2(_wind.dot(Vector2(_east.dot(_frame_east()), _east.dot(_frame_north()))),
			_wind.dot(Vector2(_up.cross(_east).dot(_frame_east()), _up.cross(_east).dot(_frame_north())))) * delta
	if Time.get_ticks_msec() - _seen_ms > 250:
		_seen_ms = Time.get_ticks_msec()
		_want = _weather()
	var ease := 1.0 - exp(-delta * 3.0 / EASE_S)
	if hold != null:
		mood = hold
		_plain = mood
		_own_rain = mood.y
		_fair = mood.x
		_bolts = mood.y if mood.y > 0.45 else 0.0   # a held storm thunders, for the flash check
		_area_on = 0.0
	else:
		mood = mood.lerp(_want, ease)
		_plain = _plain.lerp(_want_plain, ease)
		_warm = lerpf(_warm, _want_warm, ease)
		_clear = lerpf(_clear, _want_clear, ease)
		_own_rain = lerpf(_own_rain, _want_own, ease)
		_fair = lerpf(_fair, _want_fair, ease)
		_bolts = lerpf(_bolts, _want_bolts, ease)
		_wind = _wind.lerp(_want_wind, ease)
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
	var field := _draw_field(km, seen, moving)
	var under := 1.0 - shell_share()    # the share of the clouds that are this pass's own
	# Seen from well above, a storm's tops are in the sun: its gloom belongs to what lies under it.
	var gloomy := 1.0 - 0.8 * smoothstep(log(2.5), log(18.0), log(maxf(height, 0.01)))
	RenderingServer.global_shader_parameter_set("u_air_mood", Vector4(0.0 if _no_clouds else air.x * (1.0 - over), 0.0 if _no_rain else mood.y * seen * gloomy, air.z, air.w))
	_mat.set_shader_parameter("field_fair", 0.0 if _no_clouds else _fair * (1.0 - over))
	var look: Dictionary = _area.get("look", PLAIN)
	var off := Vector2.ZERO
	if not _area.is_empty():
		var there: Vector3 = _area["dir"]
		var flat := there - _up * there.dot(_up)
		off = Vector2(flat.dot(_east), flat.dot(_up.cross(_east))).normalized() * _up.angle_to(there) * km
	var cloudy: float = look["cloud"]
	RenderingServer.global_shader_parameter_set("u_air_area", Vector4(off.x, off.y, maxf(float(_area.get("radius_km", 1.0)), 1.0),
		0.0 if _no_clouds or cloudy < 0.0 else _area_on * minf(seen, under * 1.5)))
	RenderingServer.global_shader_parameter_set("u_air_look", Vector4(maxf(cloudy, 0.0), 0.0 if _no_rain else float(look.get("rain", 0.0)),
		0.0 if _no_rain or field > 0.0 else _own_rain * seen,
		maxf(float(look.get("clear", 0.0)), 1.0 if look.has("rain") else 0.0)))
	_open_up(eye, seen)
	var day := smoothstep(-0.14, 0.12, main.rig.target.dot(sun)) if day_night > 0.5 else 1.0
	var lean := _lean()
	var gale := smoothstep(GALE_MS.x, GALE_MS.y, wind_ms()) * smoothstep(0.2, 0.6, mood.y)
	_mat.set_shader_parameter("rain_lean", lean * 0.8)
	_mat.set_shader_parameter("gale", 0.0 if _no_rain else gale)
	_mat.set_shader_parameter("gale_way", lean.normalized() if lean != Vector2.ZERO else Vector2(1.0, 0.0))
	rain.update(main.rig, km, _east, _up, 0.0 if _no_rain else mood.y * on, Color(0.52, 0.58, 0.65) * lerpf(0.30, 1.0, day), delta if moving else 0.0, lean, gale)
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


# East and north on the ground under the camera.
func _frame_east() -> Vector3:
	return RegionView.frame_at(_up)[2]


func _frame_north() -> Vector3:
	return RegionView.frame_at(_up)[1]


# The wind in the air frame's x and z, as how far the rain leans for each unit it falls.
func _lean() -> Vector2:
	var way: Vector3 = _frame_east() * _wind.x + _frame_north() * _wind.y
	var flat := Vector2(way.dot(_east), way.dot(_up.cross(_east))) * (WIND_MS / WIND_KM_S / FALL_MS)
	return flat.limit_length(LEAN_MOST)


# The wind where the camera looks, as shown, in m/s (held between 3 and 30).
func wind_ms() -> float:
	return _wind.length() / WIND_KM_S * WIND_MS


# The cloud shell hands over to this pass as the camera comes down: it sinks toward the clouds' own
# height, so that what is seen from above stays where it was, and gives way as this pass draws the same
# storms (SHELL_GIVES_KM). Between the two nothing is left bare.
func _hand_over(eye: Vector3, ground: float, km: float) -> void:
	var height := clampf(_height * SHELL_PER_KM, SHELL_KM.x, SHELL_KM.y)
	var radius := minf(maxf(ground, 1.0) + height / km, Globe.SHELL_RADIUS)
	var fair := 1.0 - (1.0 - smoothstep(log(30.0), log(110.0), log(maxf(_height, 0.01)))) * mix_on
	main.globe.set_shell_handover(shell_share(), radius, eye.length(), fair)


# The storms round the view, drawn for the air pass to read. Returns how much of it shows.
func _draw_field(km: float, seen: float, moving: bool) -> float:
	var tables: Array = main.weather_view.tables()
	var show := 0.0 if hold != null or int(tables[2]) == 0 or _no_clouds and _no_rain else seen
	_field.render_target_update_mode = SubViewport.UPDATE_ALWAYS if show > 0.0 else SubViewport.UPDATE_DISABLED
	var target: Vector3 = main.rig.target
	var flat := target - _up * target.dot(_up)
	var looked := Vector2(flat.dot(_east), flat.dot(_up.cross(_east))) * km
	# (from above, the deck reaches far toward the horizon)
	var half := clampf(maxf(_height * maxf(5.0, 30.0 * smoothstep(3.0, 8.0, _height)), looked.length() * 2.0), FIELD_HALF_KM.x, FIELD_HALF_KM.y)
	var middle := looked * 0.6
	_mat.set_shader_parameter("field_at", Vector4(middle.x, middle.y, half, show))
	_mat.set_shader_parameter("field_deck", 1.0 - shell_share())
	_mat.set_shader_parameter("field_gain", Vector2(0.0 if _no_clouds else 1.0, 0.0 if _no_rain else 1.0))
	_mat.set_shader_parameter("field_rain", 0.0 if _no_rain else _near_rain * show * (1.0 - smoothstep(0.5, 0.9, shell_share())))   # (under a whole shell no curtain shows)
	if show <= 0.0:
		return 0.0
	_field_mat.set_shader_parameter("storm_rows", tables[0])
	_field_mat.set_shader_parameter("storm_index", tables[1])
	_field_mat.set_shader_parameter("storm_count", tables[2])
	_field_mat.set_shader_parameter("flow_time", float(main.flow_time))
	_field_mat.set_shader_parameter("drift", 0.0 if Game.settings.reduce_motion else 1.0)
	_field_mat.set_shader_parameter("detail", float(GraphicsQuality.value("cloud_detail")))
	_field_mat.set_shader_parameter("up_ws", _up)
	_field_mat.set_shader_parameter("east_ws", _east)
	_field_mat.set_shader_parameter("north_ws", _up.cross(_east))
	_field_mat.set_shader_parameter("middle", middle)
	_field_mat.set_shader_parameter("half_km", half)
	_field_mat.set_shader_parameter("planet_km", km)
	_field_mat.set_shader_parameter("radius_m", km * 1000.0)
	return show


# How hard a rain of so many mm an hour is drawn, 0..1: under 1 a grey sky with hardly a drop, about 5
# steady, HARDEST_MM_H and more the hardest. (air.gdshaderinc's air_rain_curve.)
static func rain_strength(mm_h: float) -> float:
	return pow(clampf(mm_h / HARDEST_MM_H, 0.0, 1.0), 0.6)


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
	# The climate's own sky between storms.
	var cover := lerpf(0.30, 0.62, smoothstep(150.0, 1700.0, rain)) - 0.16 * dry
	var mist := lerpf(0.10, 0.42, smoothstep(400.0, 1900.0, rain)) * lerpf(1.25, 0.7, smoothstep(4.0, 24.0, warm)) * 0.9
	var dust := dry * smoothstep(8.0, 22.0, warm) * 0.16
	var wind := Vector2(float(info.get("wind_east_ms", 0.0)), float(info.get("wind_north_ms", 0.0)))
	# And the storm over the place, if there is one. A cast's own is left to LOOKS.
	var sky: Dictionary = main.weather_view.at(place)
	var cast: bool = String(sky.get("kind", "")) == "called"
	var storm := 0.0 if cast else rain_strength(float(sky.get("rain_mm_h", 0.0)))
	wind += Vector2(float(sky.get("wind_east", 0.0)), float(sky.get("wind_north", 0.0)))
	_want_fair = cover * (1.0 - float(sky.get("clear", 0.0)))
	cover = _want_fair if cast else maxf(_want_fair, float(sky.get("cloud", 0.0)))
	dust = maxf(dust, float(sky.get("dust", 0.0)))
	_want_bolts = 0.0 if cast else float(sky.get("lightning", 0.0))
	var speed := wind.length()
	_want_wind = (wind / speed if speed > 0.01 else Vector2(-1.0, 0.0)) * WIND_KM_S * clampf(speed / WIND_MS, 0.3, WIND_MOST)
	_near_rain = maxf(storm, _rain_round(place))
	_want_own = storm
	# From high up the storms are the cloud shell's to draw: only the land's own sky is left to this pass.
	_want_plain = Vector4(clampf(_want_fair, 0.0, 1.0), 0.0, dust * (1.0 - storm), mist * (1.0 - 0.8 * dry))
	_want_warm = 0.0
	_want_clear = 0.0
	_want_area = {}
	var nearest := 0.0
	var sim := Vector3(cover, storm, _want_fair)   # the sky before any cast
	for a in _areas():
		var look: Dictionary = a["look"]
		var far := place.angle_to(a["dir"]) * float(main.state.params.radius_km) / float(a["radius_km"])
		var here: float = float(a["on"]) * (1.0 - smoothstep(0.62, 1.0, far))
		if look["cloud"] >= 0.0:
			cover = lerpf(cover, look["cloud"], here)
		var wet: float = look.get("rain", 0.0)
		# A sky held clear is already out of the simulation's storm (storms::local): not twice. It does undo
		# what a cast made before it has laid over that sky.
		if look.has("held"):
			cover = lerpf(cover, sim.x, here)
			storm = lerpf(storm, sim.y, here)
			_want_fair = lerpf(_want_fair, sim.z, here)
			if here > 0.5:   # nor is that cast's cloud still drawn over the place
				_want_area = {}
				nearest = 0.0
		var parts := 0.0 if look.has("held") else here * float(look.get("clear", 0.0))
		storm = maxf(storm * (1.0 - parts), wet * here)
		_want_fair = lerpf(_want_fair, maxf(look["cloud"], 0.0), here) if look["cloud"] >= 0.0 else _want_fair
		_want_own *= 1.0 - parts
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


# The hardest rain round the view, whether or not it falls on the place looked at.
func _rain_round(place: Vector3) -> float:
	var km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var far := clampf(_height * 1.5, 40.0, 400.0) / km
	var f := RegionView.frame_at(place)
	var most := 0.0
	for i in 8:
		var way: Vector3 = (f[2] as Vector3) * cos(i * TAU / 8.0) + (f[1] as Vector3) * sin(i * TAU / 8.0)
		var sky: Dictionary = main.weather_view.at((place + way * far * (1.0 if i % 2 == 0 else 0.5)).normalized())
		if String(sky.get("kind", "")) != "called":
			most = maxf(most, rain_strength(float(sky.get("rain_mm_h", 0.0))))
	return most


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
	var weather := maxf(_area_on * float(_area.get("look", {}).get("rain", 0.0) > 0.0), maxf(_own_rain, _near_rain)) * seen
	weather *= smoothstep(4.0, 9.0, _height)      # from under the cloud nothing stands before the land
	if weather <= 0.01:
		_mat.set_shader_parameter("clearing_on", Vector3.ZERO)
		main.globe.set_shell_opening(PackedVector4Array(), Vector3.ZERO)
		return
	var places := [main.rig.target * main.rig._pivot_shown, Vector3.ZERO, Vector3.ZERO]
	if main._pointer_on_map() and main.is_inside_tree() and main.ui.visible:
		places[1] = main.pick(main.get_viewport().get_mouse_position())
	places[2] = main.weather_target if main.weather_target != Vector3.ZERO else _page_place()
	var reach := [0.30, 0.13, 0.16]        # in radians of the view: a fair part of it round the middle, less round the pointer
	var ways := PackedVector4Array()
	var on := Vector3.ZERO
	var world := PackedVector4Array()
	var rate := 1.0 - exp(-get_process_delta_time() * 5.0)
	for i in 3:
		var there: bool = places[i] != Vector3.ZERO
		if there:
			_open_at[i] = places[i] if _open[i] < 0.02 or i != 1 else (_open_at[i] as Vector3).lerp(places[i], rate)
		_open[i] = lerpf(_open[i], 1.0 if there else 0.0, rate if i > 0 else 1.0)
		var d := (_open_at[i] as Vector3) - eye
		var w := d.normalized()
		ways.append(Vector4(w.dot(_east), w.dot(_up), w.dot(_up.cross(_east)), reach[i]))
		world.append(Vector4(w.x, w.y, w.z, reach[i]))
		on[i] = _open[i] * weather * (0.85 if i == 0 else 1.0)
	_mat.set_shader_parameter("clearing", ways)
	_mat.set_shader_parameter("clearing_on", on)
	# From high up a storm is looked at, not through.
	main.globe.set_shell_opening(world, on * Vector3(1.0, 0.45, 1.0) * (1.0 - smoothstep(30.0, 80.0, _height)))   # (softly round the pointer: a hole in a white deck shows)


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


# Lightning where the storm has it: a flash within the cloud and its stroke, near the place looked at. None
# with Reduce flashes.
func _lightning(delta: float) -> void:
	if Game.settings.reduce_flashes:
		_flash = 0.0
		_mat.set_shader_parameter("flash", Vector4.ZERO)
		return
	var power := _bolts
	if String(_area.get("key", "")).begins_with("cast") and float(_area.get("look", {}).get("rain", 0.0)) > 0.0:
		power = maxf(power, 0.6 * mood.y * _area_on)     # a called monsoon thunders
	if not main.weather_view.frame.get("live", true):
		power *= WeatherView.FAST_RATE
	if power * weather_on() > 0.1 and delta > 0.0:
		_next_flash_s -= delta
		if _next_flash_s <= 0.0:
			_next_flash_s = randf_range(0.09, 0.2) if _flash > 0.2 and randf() < 0.45 else randf_range(2.5, 7.0) / maxf(power, 0.3)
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
