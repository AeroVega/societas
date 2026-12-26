# What the world is like where a close view of the age of life is set: read from the simulation as it
# stands at that chapter, with everything the player has done to it. It is plain data (numbers, vectors
# and arrays), so that what is shown can be chosen and built from it alone (life_casting.gd,
# life_scene.gd), on a worker thread or in a test, and comes out the same each time.
#
# Bearings are radians from north toward east, as a camera's heading is (RegionView.frame_at).
class_name LifeSetting
extends RefCounted

const RINGS_KM := [0.15, 0.3, 0.5, 0.8, 1.2, 1.8, 2.6, 3.6, 5.0, 7.0, 10.0, 14.0, 20.0, 28.0, 40.0]
const SPOKES := 32
# The land out to the horizon, for what stands behind a close view.
const FAR_RINGS := 48
const FAR_SPOKES := 144
const FAR_FROM_M := 28.0
const FAR_TO_M := 62000.0
const NO_WAY := 1.0e6            # so far that it is not there (km)
const COAST_KM := 15.0           # so near that people live by the sea
const RIVER_KM3 := 0.25          # what carries less is a stream nobody would point at
const COLD_BIOMES := [1, 2, 3, 4, 5]
const WOODED := [4, 8, 9, 13, 14]
const OPEN := [3, 7, 11, 12]
const DRY := [5, 6, 10]


static func read(main: Node, chapter: Dictionary) -> Dictionary:
	var sim: Object = main.sim
	var state: Dictionary = main.state
	var radius: float = float(state["params"]["radius_km"])
	var place: Vector3 = (chapter["place"] as Vector3).normalized()
	var info: Dictionary = sim.cell_info(sim.cell_at(place))
	var climate: Dictionary = state.get("climate", {})
	# What grows here and is seen on the way down; the chapter's own word is for the land round about.
	var grows := int(info.get("biome", 0))
	var out := {
		"kind": int(chapter["kind"]), "detail": int(chapter.get("detail", 0)), "myr": float(chapter.get("years", 0.0)) / 1e6,
		"place": place, "lat": rad_to_deg(asin(clampf(place.y, -1.0, 1.0))),
		"biome": grows if grows > 1 else int(chapter.get("habitat", 7)),
		"temp_c": float(info.get("annual_temperature_c", 15.0)), "rain_mm": float(info.get("annual_precipitation_mm", 800.0)),
		"ice": float(info.get("ice", 0.0)), "height_m": sim.ground_height_m(place) - float(state["params"]["ocean_level_m"]),
		"ocean_share": float(climate.get("ocean_share", 0.7)), "planet_c": float(climate.get("global_mean_temperature_c", 15.0)),
		"gravity": float(state.get("physics", {}).get("gravity_ms2", 9.81)), "air_bar": float(state.get("atmosphere", {}).get("total_bar", 1.0)),
		"tilt_deg": float(state["params"].get("axial_tilt_deg", 23.4)),
		"taken": float(chapter.get("share", 0.0)), "amount": float(chapter.get("amount", 0.0)),
	}
	# The planet's own seed and this place: the same history looks the same however often it is seen.
	out["seed"] = hash([int(state.get("seed", 0)), out["kind"], out["detail"],
		Vector3i(place * 4096.0), int(out["myr"])])
	out.merge(_sky(main))
	out.merge(_around(sim, place, radius))
	out.merge(_fire(sim, place, radius))
	out.merge(_river(sim, place, radius) if out["kind"] >= LifePassages.ASHORE else {"river_km": NO_WAY, "river_at": 0.0, "river_km3": 0.0})
	out["edits"] = _edits(sim, place, radius)
	out["wooded"] = 1.0 if out["biome"] in WOODED else 0.0
	out["open"] = 1.0 if out["biome"] in OPEN else 0.0
	out["dry"] = 1.0 if out["biome"] in DRY else 0.0
	# What happens at the water's edge is seen from there: the land behind it is the coast's own.
	var seat := place
	if out["coast_km"] <= {LifePassages.ASHORE: 40.0, LifePassages.PEOPLE: COAST_KM}.get(out["kind"], -1.0) and out["height_m"] >= 0.0:
		seat = _off(RegionView.frame_at(place), out["coast_at"], out["coast_km"] / radius)
	out["far"] = _far(sim, seat, radius)
	return out


static func _sky(main: Node) -> Dictionary:
	var m: ShaderMaterial = main.globe._horizon_material if main.get("globe") != null else null
	var tint: Variant = m.get_shader_parameter("tint") if m != null else null
	var thick: Variant = m.get_shader_parameter("thickness") if m != null else null
	return {"sky_tint": tint if tint is Color else Color(0.35, 0.62, 1.0), "sky_thick": float(thick) if thick != null else 0.0}


# A direction `far` (radians) from `place` on a bearing.
static func _off(f: Array, bearing: float, far: float) -> Vector3:
	return ((f[0] as Vector3) * cos(far) + ((f[1] as Vector3) * cos(bearing) + (f[2] as Vector3) * sin(bearing)) * sin(far)).normalized()


# Where the sea is, how much of what is seen it is, and where the land stands highest.
static func _around(sim: Object, place: Vector3, radius: float) -> Dictionary:
	var f := RegionView.frame_at(place)
	var dirs := PackedVector3Array([place])
	for r: float in RINGS_KM:
		for s in SPOKES:
			dirs.append(_off(f, TAU * s / SPOKES, r / radius))
	return of_heights(sim.drawn_heights(dirs))


# The same from the heights alone (metres above the sea; under 0 the sea's floor): the place's, then ring by ring.
static func of_heights(h: PackedFloat32Array) -> Dictionary:
	var coast := NO_WAY
	var toward := Vector2.ZERO
	var land := NO_WAY
	var land_way := Vector2.ZERO
	var wet := 0
	var climb := 0.0
	var climb_at := 0.0
	var top := 0.0
	var rough := 0.0
	var last := h[0]
	for r in RINGS_KM.size():
		var km: float = RINGS_KM[r]
		for s in SPOKES:
			var a := TAU * s / SPOKES
			var v := h[1 + r * SPOKES + s]
			if v < 0.0:
				wet += 1
				if coast >= NO_WAY or km <= coast * 1.9:
					coast = minf(coast, km)
					toward += Vector2(cos(a), sin(a)) / km
			elif land >= NO_WAY or km <= land * 1.9:
				land = minf(land, km)
				land_way += Vector2(cos(a), sin(a)) / km
			var rise := (v - maxf(h[0], 0.0)) / (km * 1000.0)
			if rise > climb and km >= 1.0:
				climb = rise
				climb_at = a
			top = maxf(top, v)
			if km <= 5.0:
				rough += absf(v - last)
			last = v
	return {"coast_km": coast, "coast_at": toward.angle() if toward.length() > 1e-6 else 0.0,
		"land_km": land, "land_at": land_way.angle() if land_way.length() > 1e-6 else 0.0,
		"sea_share": float(wet) / (RINGS_KM.size() * SPOKES), "climb": climb, "climb_at": climb_at, "top_m": top,
		"rough_m": rough / (9 * SPOKES)}


# How near the planet's own fire comes to the surface here.
static func _fire(sim: Object, place: Vector3, radius: float) -> Dictionary:
	var g: Dictionary = sim.ground_at(place)
	var out := {"volcanic": float(g.get("volcanic", 0.0)), "volcano_km": float(g.get("volcano_km", NO_WAY)), "volcano_at": 0.0}
	if out["volcano_km"] < 0.0:
		out["volcano_km"] = NO_WAY
	var f := RegionView.frame_at(place)
	var best := INF
	var cold := INF               # what has burnt out leaves its rock: one the player raised, an age ago
	var all := []
	for v in sim.plate_info().get("volcanoes", []):
		all.append(v["direction"])
	for v in sim.get_craft().get("volcanoes", []):
		if v["active"]:
			all.append(v["direction"])
		else:
			cold = minf(cold, (v["direction"] as Vector3).angle_to(place))
	for at: Vector3 in all:
		var far := at.angle_to(place)
		if far < best:
			best = far
			out["volcano_at"] = atan2(at.dot(f[2]), at.dot(f[1]))
	out["volcano_km"] = minf(out["volcano_km"], best * radius) if best < INF else out["volcano_km"]
	out["lava_km"] = minf(out["volcano_km"], cold * radius)
	return out


# The nearest running water worth the name.
static func _river(sim: Object, place: Vector3, radius: float) -> Dictionary:
	var rivers: Dictionary = sim.get_rivers()
	var from: PackedVector3Array = rivers["from"]
	var to: PackedVector3Array = rivers["to"]
	var flow: PackedFloat32Array = rivers["flow_km3"]
	var near := 60.0 / radius
	var best := INF
	var at := place
	var carries := 0.0
	for i in flow.size():
		if flow[i] < RIVER_KM3 or from[i].dot(place) < 0.9995:
			continue
		var a := from[i]
		var way := to[i] - a
		var p := a + way * clampf((place - a).dot(way) / maxf(way.length_squared(), 1e-18), 0.0, 1.0)
		var far := p.distance_to(place)
		# A great river a little further off is the one people would speak of.
		var weighs := far / (1.0 + 0.25 * log(1.0 + flow[i]))
		if far < near and weighs < best:
			best = weighs
			at = p
			carries = flow[i]
	if best == INF:
		return {"river_km": NO_WAY, "river_at": 0.0, "river_km3": 0.0}
	var f := RegionView.frame_at(place)
	return {"river_km": at.distance_to(place) * radius, "river_at": atan2(at.dot(f[2]), at.dot(f[1])), "river_km3": carries}


# What has befallen the land hereabouts, by the world's own story: [{kind, km, at, title}..], the nearest first.
static func _edits(sim: Object, place: Vector3, radius: float) -> Array:
	var f := RegionView.frame_at(place)
	var out := []
	for e in sim.get_craft().get("story", []):
		if not e["placed"]:
			continue
		var at: Vector3 = (e["direction"] as Vector3).normalized()
		var km := at.angle_to(place) * radius
		if km < 600.0:
			out.append({"kind": int(e["kind"]), "km": km, "at": atan2(at.dot(f[2]), at.dot(f[1])), "title": e["title"]})
	out.sort_custom(func(a, b): return a["km"] < b["km"])
	return out.slice(0, 6)


# --- The land out to the horizon ---------------------------------------------------------------------

static func far_radius(ring: int) -> float:
	return FAR_FROM_M * pow(FAR_TO_M / FAR_FROM_M, float(ring) / (FAR_RINGS - 1))


static func _far(sim: Object, place: Vector3, radius: float) -> Dictionary:
	var f := RegionView.frame_at(place)
	var dirs := PackedVector3Array([place])
	for r in FAR_RINGS:
		var far := far_radius(r) * 0.001 / radius
		for s in FAR_SPOKES:
			dirs.append(_off(f, TAU * s / FAR_SPOKES, far))
	var cells: PackedInt32Array = sim.map_samples(dirs, false).get("cells", PackedInt32Array())
	var b_tex: PackedByteArray = sim.get_texture_b()
	var biomes := PackedByteArray()
	biomes.resize(dirs.size())
	for i in mini(cells.size(), biomes.size()):
		if cells[i] >= 0 and cells[i] * 8 + 1 < b_tex.size():
			biomes[i] = int(round(b_tex.decode_half(cells[i] * 8)))
	return {"high": sim.drawn_heights(dirs), "biome": biomes, "radius_m": radius * 1000.0}
