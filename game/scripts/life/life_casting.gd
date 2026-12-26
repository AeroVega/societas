# Which close view a chapter of the age of life comes down to, and how it is made up: chosen from what the
# world is like at that place (LifeSetting.read) and nothing else, so another world, or this one after the
# player has changed it, is seen for what it is, and the same history looks the same each time.
#
# A play is a scene of life_scenes/ under conditions: the first of a kind's whose every reading lies within
# its bounds is played. The look of it is then worked out from the same readings (sea, air).
class_name LifeCasting
extends RefCounted

# {scene, when: {reading: [least, most]}, says: [..] (what the caption calls this place)}
const PLAYS := {
	LifePassages.FIRST_LIFE: [
		{"scene": "vents", "when": {"detail": [0, 0]}},
		{"scene": "springs", "when": {"volcano_km": [0, 330]}},
		# In a sea that rises and falls with hard seasons, or where rivers would bury what stays low, they build tall.
		{"scene": "shallows", "make": "columns", "when": {"tilt_deg": [40, 90]}},
		{"scene": "shallows", "make": "columns", "when": {"rain_mm": [1500, 1e9]}},
		{"scene": "shallows", "make": "reef", "when": {"temp_c": [24, 100]}},
		{"scene": "shallows", "make": "mounds", "when": {}},
	],
	LifePassages.OXYGEN: [
		{"scene": "flats", "make": "ashen", "when": {"lava_km": [0, 330]}},
		{"scene": "flats", "make": "cays", "when": {"sea_share": [0.80, 1.0]}},
		{"scene": "flats", "make": "coast", "when": {}},
	],
	LifePassages.ASHORE: [
		{"scene": "landfall", "make": "shingle", "when": {"temp_c": [-60, 12]}},
		{"scene": "landfall", "make": "ashen", "when": {"lava_km": [0, 160]}},
		{"scene": "landfall", "make": "river", "when": {"rain_mm": [2300, 1e9], "river_km": [0, 60]}},
		{"scene": "landfall", "make": "rocks", "when": {"rough_m": [3.0, 1e9], "top_m": [250, 1e9]}},
		{"scene": "landfall", "make": "rocks", "when": {"temp_c": [-60, 19]}},
		{"scene": "landfall", "make": "beach", "when": {}},
	],
	LifePassages.PRESSURE: [
		{"scene": "ice", "when": {"detail": [1, 1]}},
		{"scene": "drought", "make": "cold", "when": {"detail": [2, 2], "temp_c": [-60, 9]}},
		{"scene": "drought", "make": "warm", "when": {"detail": [2, 2]}},
		{"scene": "seasons", "when": {}},
	],
	LifePassages.PEOPLE: [
		{"scene": "makers", "make": "coast", "when": {"coast_km": [0, LifeSetting.COAST_KM]}},
		{"scene": "makers", "make": "shelter", "when": {"dry": [1, 1]}},
		{"scene": "makers", "make": "plain", "when": {"open": [1, 1]}},
		{"scene": "makers", "make": "heights", "when": {"temp_c": [-60, 6.5]}},
		{"scene": "makers", "make": "shelter", "when": {"height_m": [600, 1e9], "rain_mm": [0, 950]}},
		{"scene": "makers", "make": "uplands", "when": {"height_m": [1100, 1e9]}},
		{"scene": "makers", "make": "heights", "when": {"temp_c": [-60, 9.5]}},
		{"scene": "makers", "make": "warm_river", "when": {"biome": [13, 14]}},
		{"scene": "makers", "make": "river", "when": {}},
	],
}

const SCENES := {
	"shallows": "life_first_sea", "springs": "life_springs", "vents": "life_springs", "flats": "life_bloom", "landfall": "life_landfall",
	"ice": "life_ice", "drought": "life_drought", "seasons": "life_seasons", "makers": "life_makers",
}


static var forced := {}                 # another scene (or its script) than would be chosen, to look at (tests/life_lab.gd)


# {scene, make} for a chapter in this setting; {} where it has no close view.
static func choose(setting: Dictionary) -> Dictionary:
	if not forced.is_empty():
		return {"scene": forced["scene"], "make": forced.get("make", "")}
	for play: Dictionary in PLAYS.get(int(setting["kind"]), []):
		var fits := true
		for reading: String in play["when"]:
			var v := float(setting.get(reading, 0.0))
			fits = fits and v >= float(play["when"][reading][0]) and v <= float(play["when"][reading][1])
		if fits:
			return {"scene": play["scene"], "make": play.get("make", "")}
	return {}


static func scene(setting: Dictionary) -> LifeScene:
	var part := choose(setting)
	if part.is_empty():
		return null
	var path := _script_of(part["scene"])
	var made: GDScript = ResourceLoader.load_threaded_get(path) if ResourceLoader.load_threaded_get_status(path) != ResourceLoader.THREAD_LOAD_INVALID_RESOURCE else load(path)
	_known[path] = made
	return made.new(setting, part)


static var _known := {}                 # the scenes' scripts, kept once loaded


static func _script_of(what: String) -> String:
	return "res://scripts/life/life_scenes/%s.gd" % SCENES[what] if what in SCENES else what


# Every script a scene can be made from.
static func scripts() -> Array:
	var out := []
	for what: String in SCENES:
		if not _script_of(what) in out:
			out.append(_script_of(what))
	return out


# --- The look of a place, from its readings -----------------------------------------------------------------

# Sunlight by how high the sun stands (degrees): it reddens through more air.
static func sunlight(high: float, setting := {}) -> Color:
	var h := maxf(sin(deg_to_rad(high)), 0.0) + 0.07
	var thick := 1.0 + 1.2 * float(setting.get("sky_thick", 0.0))
	return Color(exp(-0.030 / h), exp(-0.105 / h * thick), exp(-0.265 / h * thick))


static func way(azimuth: float, high: float) -> Vector3:
	var a := deg_to_rad(azimuth)
	var e := deg_to_rad(high)
	return Vector3(sin(a) * cos(e), sin(e), -cos(a) * cos(e))


# The air of this planet over this place: {sky: life_sky's uniforms, air: what the scene's materials share,
# sun: [direction, colour, energy]}. `early` is 1 before there was oxygen in it, 0 after.
static func air(setting: Dictionary, azimuth: float, high: float, early := 0.0, with := {}) -> Dictionary:
	var tint: Color = setting.get("sky_tint", Color(0.35, 0.62, 1.0))
	var thick: float = setting.get("sky_thick", 0.0)
	var t := Color(clampf(tint.r / 0.35, 0.65, 1.45), clampf(tint.g / 0.62, 0.65, 1.45), clampf(tint.b, 0.65, 1.45))
	var zenith := Color(0.16 * lerpf(1.0, t.r, 0.5), 0.36 * lerpf(1.0, t.g, 0.5), 0.68 * lerpf(1.0, t.b, 0.5))
	var horizon := Color(0.66, 0.79, 0.90).lerp(Color(0.80, 0.76, 0.68), thick * 0.7) * Color(lerpf(1.0, t.r, 0.3), lerpf(1.0, t.g, 0.3), lerpf(1.0, t.b, 0.3))
	var damp := smoothstep(300.0, 2600.0, float(setting["rain_mm"]))
	var low := 1.0 - smoothstep(6.0, 34.0, high)
	horizon = horizon.lerp(Color(0.95, 0.76, 0.56), 0.50 * low)
	zenith = zenith.lerp(Color(0.24, 0.32, 0.54), 0.35 * low)
	# Before oxygen: methane and its haze, and carbon dioxide by the bar. A tawny sky with a pale sun.
	zenith = zenith.lerp(Color(0.62, 0.42, 0.24), early)
	horizon = horizon.lerp(Color(0.88, 0.67, 0.42), early)
	var sun := sunlight(high, setting).lerp(Color(1.0, 0.80, 0.52), 0.6 * early)
	var glare := Color(1.0, 0.86, 0.66).lerp(Color(1.0, 0.62, 0.32), low * 0.8).lerp(Color(1.0, 0.76, 0.46), early)
	var toward := way(azimuth, high)
	var out := {
		"sky": {"zenith": zenith, "horizon": horizon, "haze_sun": glare, "toward_sun": toward, "sun_colour": sun,
			"thick": clampf(thick + 0.35 * damp + 0.5 * early, 0.0, 1.0), "cover": lerpf(0.24, 0.62, damp), "high_cover": lerpf(0.30, 0.55, damp),
			"cloud_lit": Color(1.0, 0.985, 0.96).lerp(Color(1.0, 0.84, 0.62), 0.7 * early), "cloud_dark": Color(0.56, 0.62, 0.70).lerp(Color(0.62, 0.45, 0.32), early),
			"below": Color(0.30, 0.28, 0.24)},
		"air": {"haze": horizon.lerp(zenith, 0.12), "haze_sun": glare, "haze_km": lerpf(60.0, 17.0, damp) * lerpf(1.0, 0.35, early), "mist": 0.0},
		"sun": [toward, sun, 1.55 * smoothstep(-4.0, 14.0, high)],
	}
	for part: String in with:
		(out[part] as Dictionary).merge(with[part], true)
	return out


# The sand of its shores: ground from the land it has, golden; with little land to grind, what is left of
# shells, near white; and red with rust where the land is wide and mostly dry.
static func sand(setting: Dictionary) -> Array:
	var sea_covers := float(setting.get("ocean_share", 0.7))
	var golden: Color = LifeScene.SAND[1]
	return [LifeScene.SAND[0], golden.lerp(Color(0.90, 0.875, 0.81), smoothstep(0.74, 0.88, sea_covers)).lerp(Color(0.70, 0.50, 0.33), 1.0 - smoothstep(0.48, 0.64, sea_covers))]


# The sea's water here: {water, murk, beams, sky}. Warm clear water is blue, cold water green with what lives
# in it, a river's mouth brown; before oxygen iron makes it green, and what is fire-fed is yellow with sulphur.
static func sea(setting: Dictionary, early := 0.0) -> Dictionary:
	var warm := smoothstep(6.0, 27.0, float(setting["temp_c"]))
	var water := Color(0.055, 0.30, 0.29).lerp(Color(0.035, 0.36, 0.50), warm)
	var silt := smoothstep(1800.0, 4500.0, float(setting["rain_mm"])) * (1.0 - smoothstep(0.3, 0.9, float(setting["sea_share"]))) * 0.45
	water = water.lerp(Color(0.30, 0.33, 0.20), silt)
	water = water.lerp(Color(0.10, 0.37, 0.26), early * 0.75)
	return {"water": water, "murk": lerpf(0.115, 0.070, warm) + 0.06 * silt + 0.025 * early, "beams": lerpf(0.85, 1.1, warm) * (1.0 - 0.25 * early)}
