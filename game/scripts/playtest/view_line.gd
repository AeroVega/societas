# One line of text that says exactly what the camera sees: the world (seed and year), the camera's
# pose, the map shown and the light and clouds over it. The game copies and opens it (the developer
# panel), a bug bundle holds one, and the capture tools take one as --view-line="..." or as a
# view's "view" in a views file (settlement_shots.gd).
#
#   societas-view v1 seed=22 year=418 era=417.312500 lat=12.345678901 lon=-33.123456789 km=4.512000
#   heading=34.1000 tilt=28.3000 side=0.3469 map=0 sun=101.2000,-8.1000 season=3.1000 clock=123.400
#   clouds=x,y,turn,cover,storm,dust,mist
#
# Angles are in degrees, `km` is the distance to the ground looked at, `era` the planet years since
# the people emerged ("age" instead, before that: the planet's age in Earth years). `side` is how far
# left of the middle the place looked at stands, in half widths of the picture (left out for none).
class_name ViewLine
extends RefCounted

const HEAD := "societas-view"
const VERSION := "v1"
const _NEEDED := ["seed", "lat", "lon", "km", "heading", "tilt"]
const _LISTS := {"sun": 2, "clouds": 7}


static func of(main: Node) -> String:
	var s: Dictionary = main.state
	var rig: CameraRig = main.rig
	var at := CameraRig.lat_lon_of(main.view_target_dir()) if main.flat_map_active() else rig.lat_lon()
	var parts := [HEAD, VERSION, "seed=%s" % str(s.get("seed", 0))]
	if s.get("locked", false):
		var era := float(s.get("era_years", 0.0))
		parts.append("year=%d era=%.6f" % [int(floor(era)) + 1, era])
	else:
		parts.append("age=%.0f" % float(s.get("time_years", 0.0)))
	parts.append("lat=%.9f lon=%.9f km=%.6f heading=%.4f tilt=%.4f" % [at[0], at[1], main.view_dist() * planet_km(main),
		0.0 if main.flat_map_active() else rad_to_deg(wrapf(rig.heading, -PI, PI)),
		90.0 if main.flat_map_active() else rad_to_deg(rig.tilt)])
	if not main.flat_map_active() and rig.side != 0.0:
		parts.append("side=%.4f" % rig.side)
	parts.append("map=%d" % main.globe.overlay)
	if main.globe.overlay != 0:
		parts.append("proj=%s" % ("flat" if main.flat_map_active() else "globe"))
	parts.append("sun=%.4f,%.4f season=%.4f clock=%.3f" % [rad_to_deg(wrapf(main._sun_lon, -PI, PI)), rad_to_deg(main._sun_decl),
		main._season_phase, main.flow_time])
	var clouds: PackedFloat64Array = main.air.pose()
	parts.append("clouds=" + ",".join(Array(clouds).map(func(v: float) -> String: return "%.4f" % v)))
	return " ".join(parts)


# {"error": why} for a line that is not one, else its fields: numbers, and lists of them.
static func parse(text: String) -> Dictionary:
	var words := text.strip_edges().split(" ", false)
	var from := words.find(HEAD)
	if from < 0:
		return {"error": "This is not a view: it does not hold \"%s\"." % HEAD}
	if from + 1 >= words.size() or words[from + 1] != VERSION:
		return {"error": "This view is of another version: this build reads %s." % VERSION}
	var out := {}
	for word in words.slice(from + 2):
		var pair := word.split("=", true, 1)
		if pair.size() != 2:
			break   # whatever follows the line
		if pair[0] == "seed":
			out["seed"] = pair[1]   # as written: a seed can be past what a float holds
		elif pair[0] == "proj":
			out["proj"] = pair[1]
		else:
			var numbers := PackedFloat64Array()
			for part in pair[1].split(","):
				if not part.is_valid_float() or not is_finite(part.to_float()):
					return {"error": "This view's %s can't be read: %s" % [pair[0], pair[1]]}
				numbers.append(part.to_float())
			if numbers.size() != int(_LISTS.get(pair[0], 1)):
				return {"error": "This view's %s can't be read: %s" % [pair[0], pair[1]]}
			out[pair[0]] = numbers if _LISTS.has(pair[0]) else numbers[0]
	for key in _NEEDED:
		if not out.has(key):
			return {"error": "This view has no %s." % key}
	if absf(out["lat"]) > 90.0 or out["km"] <= 0.0:
		return {"error": "This view looks at no place on a planet."}
	return out


# Cuts to a parsed view. The light and the clouds stay as they were in it while time stands still.
static func go(main: Node, v: Dictionary) -> void:
	if v.has("proj") and String(v["proj"]) in ["flat", "globe"]:
		main.set_thematic_projection(String(v["proj"]))
	var map := clampi(int(v.get("map", 0)), 0, Globe.SOCIETY + Globe.SOCIETY_VIEWS.size() - 1)
	if main.globe.overlay != map:
		main.set_overlay(map)
	if v.has("sun"):
		main._sun_lon = deg_to_rad(v["sun"][0])
		main._sun_decl = deg_to_rad(v["sun"][1])
		main._sky_set = true
	main._season_phase = float(v.get("season", main._season_phase))
	main.flow_time = float(v.get("clock", main.flow_time))
	main.rig.frame_lat_lon(v["lat"], v["lon"], float(v["km"]) / planet_km(main), deg_to_rad(v["heading"]), deg_to_rad(v["tilt"]))
	main.rig.side = clampf(float(v.get("side", 0.0)), -0.9, 0.9)
	main.rig.side_goal = main.rig.side
	if main.flat_map_active():
		main.flat_map.frame(MapProjection.lat_lon_to_dir(deg_to_rad(float(v["lat"])), deg_to_rad(float(v["lon"]))), float(v["km"]) / planet_km(main))
	if v.has("clouds"):
		main.air.take_pose(v["clouds"])


# What a view was taken of that this world is not: "" if it is the same world at the same moment.
static func differs(main: Node, v: Dictionary) -> String:
	var s: Dictionary = main.state
	if String(v["seed"]) != str(s.get("seed", 0)):
		return "The view is of another world: seed %s, and this one is %s." % [v["seed"], str(s.get("seed", 0))]
	var locked: bool = s.get("locked", false)
	if locked != v.has("era"):
		return "The view is from %s the people emerged." % ("before" if locked else "after")
	if locked and absf(float(v["era"]) - float(s["era_years"])) > 0.01:
		return "The view is from year %d, and this is year %d." % [int(floor(v["era"])) + 1, int(floor(float(s["era_years"]))) + 1]
	return ""


static func planet_km(main: Node) -> float:
	return maxf(float(main.state.get("params", {}).get("radius_km", 6371.0)), 1.0)
