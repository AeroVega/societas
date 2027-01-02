# The distances at which one way of drawing gives way to another, and where the camera stands in
# each now: a line, a jump or a flicker "at one zoom" is nearly always one of them. Each reads the
# number the view itself uses, so this list never says something else than the picture does.
class_name Handoffs
extends RefCounted

const NEAR_STEP := 0.04   # a switch without a fade counts as under way this close to it


# [{name, what, from, to, at (km), share (0 at `from`, 1 at `to`), active}], in the order the camera
# meets them on its way up. `what` is what the distance is measured by.
static func now(main: Node) -> Array:
	var km := ViewLine.planet_km(main)
	var rig: CameraRig = main.rig
	var up := maxf(rig.eye().length() - 1.0, 0.0) * km
	var off := rig.dist * km
	var out := []
	var by_height := func(name: String, from: float, to: float) -> void: _add(out, name, "height", from * km, to * km, up)
	var by_distance := func(name: String, from: float, to: float) -> void: _add(out, name, "distance", from * km, to * km, off)
	# Trees and rocks change by the distance from the camera, so several bands show at once in one picture.
	var rs := GraphicsQuality.range_scale()
	for pair in [["Trees", SceneryView.CLASS_TREE], ["Rocks", SceneryView.CLASS_ROCK]]:
		var paint := SceneryView.handoff(pair[1], rs)
		_add(out, "%s standing: painted into the land" % pair[0], "distance", paint.x, paint.y, off)
	_add(out, "Single trees to groves", "distance", (GroveView.FROM_KM - GroveView.FROM_BLEND_KM) * rs, (GroveView.FROM_KM + GroveView.FROM_BLEND_KM) * rs, off)
	_add(out, "Groves sink into the painted wood", "distance", (GroveView.TO_KM - GroveView.FADE_KM) * rs, GroveView.TO_KM * rs, off)
	_add(out, "Contact shade fades out", "distance", main.CONTACT_KM.x, main.CONTACT_KM.y, off)
	_add(out, "Birds and fireflies end", "height", SkyLife.SEEN_KM, SkyLife.SEEN_KM, up)
	by_height.call("Four shadow cascades to two, bounce light off", main.CLOSE_LIGHT, main.CLOSE_LIGHT)
	_add(out, "Waterfalls end", "distance", FallsView.SEEN_KM * 0.55, FallsView.SEEN_KM, off)
	_add(out, "Homes and gardens of the near layer end", "height", PlacesView.NEAR_LAYER_ALT_KM, PlacesView.NEAR_LAYER_ALT_KM, up)
	by_distance.call("Crossing models end", CrossingView.MODEL_DIST, CrossingView.MODEL_DIST)
	by_height.call("Air pass fades out, sky dome fades in", AirView.FULL, AirView.TOP)
	_add(out, "Cloud shell gives way to the air pass", "height", AirView.SHELL_GIVES_KM.x, AirView.SHELL_GIVES_KM.y, up)
	_add(out, "Cast weather fades out", "height", AirView.WEATHER_KM.x, AirView.WEATHER_KM.y, up)
	by_distance.call("World drawn about the planet's centre", CameraRig.ORIGIN_DIST, CameraRig.ORIGIN_OUT)
	by_height.call("Corner shade off", main.CORNER_SHADE, main.CORNER_SHADE)
	by_height.call("Land light to orbit light", main.NEAR_LAND.x, main.NEAR_LAND.y)
	_add(out, "Near roads to far roads", "distance", PlacesView.ROAD_HANDOFF_MIN_KM * rs, PlacesView.ROAD_HANDOFF_MAX_KM * rs, off)
	by_height.call("Horizon's sky off", Globe.HORIZON_SKY_TOP, Globe.HORIZON_SKY_TOP)
	by_distance.call("Route and trade lines fade in", RegionView.CLOSE_IN * 0.6, RegionView.CLOSE_IN)
	by_height.call("Shadows' reach grows", main.LAND_CASCADES.x, main.LAND_CASCADES.y)
	by_distance.call("Close detail: on below, off above", RegionView.CLOSE_IN, RegionView.CLOSE_OUT)
	by_distance.call("Cloud shell thickens", RegionView.CLOSE_IN, RegionView.NEAR_TOP)
	by_distance.call("Relief: true height to %d times" % Globe.EXAGGERATION, CameraRig.EXAG_NEAR, CameraRig.EXAG_FAR)
	by_height.call("Land's shadows fade out", main.ORBIT_SHADOWS.x, main.ORBIT_SHADOWS.y)
	by_distance.call("Map glyphs to the globe's own", MapGlyphs.FAR_DIST.x, MapGlyphs.FAR_DIST.y)
	by_distance.call("Terrain tiles to the globe's surface", RegionView.TILES_TO, RegionView.TILES_TO + RegionView.TILES_SLACK)
	return out


static func active(main: Node) -> Array:
	return now(main).filter(func(h: Dictionary) -> bool: return h["active"])


static func line(h: Dictionary) -> String:
	if h["from"] == h["to"]:
		return "%s at %s km (%s %s km)" % [h["name"], _km(h["from"]), h["what"], _km(h["at"])]
	return "%s, %s to %s km: %d%%" % [h["name"], _km(h["from"]), _km(h["to"]), roundi(float(h["share"]) * 100.0)]


static func _add(out: Array, name: String, what: String, from: float, to: float, at: float) -> void:
	var active := absf(at / maxf(from, 1e-9) - 1.0) < NEAR_STEP if from == to else at > from and at < to
	out.append({"name": name, "what": what, "from": from, "to": to, "at": at, "active": active,
		"share": clampf((at - from) / (to - from), 0.0, 1.0) if to > from else float(at > from)})


static func _km(v: float) -> String:
	return "%.0f" % v if v >= 100.0 else ("%.1f" % v if v >= 10.0 else "%.2f" % v)
