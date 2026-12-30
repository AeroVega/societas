# What the tool in hand would do at a place, before anything is ordered
# (scripts/world_hand.gd): it can, it cannot, or the land is already so. The
# hand sends no order unless this says it can, so a refused use costs nothing
# and changes nothing. It reads the latest snapshot; the simulation still checks
# every order it is sent.
class_name BrushCheck
extends RefCounted

enum { OK, ALREADY, NO }

const LEVEL_M := 6.0          # ground this near a height is at it (levelling settles to a few metres)
const AT_LIMIT := 0.97        # of gravity's limit: no stroke moves it further
const PATH_SAMPLES := 24
const ALONG_RIVER := 0.8      # this share of a course already river or lake: it runs there
const ROUND := [Vector2(1, 0), Vector2(0.707, 0.707), Vector2(0, 1), Vector2(-0.707, 0.707),
	Vector2(-1, 0), Vector2(-0.707, -0.707), Vector2(0, -1), Vector2(0.707, -0.707)]


static func ok() -> Dictionary:
	return {"state": OK, "reason": ""}


static func no(reason: String) -> Dictionary:
	return {"state": NO, "reason": reason}


static func already(reason: String) -> Dictionary:
	return {"state": ALREADY, "reason": reason}


# `how` is the tool as it acts (Raise flipped is "lower"), `path` the course drawn so far,
# `level` the height Flatten is heading for.
static func check(hand: WorldHand, how: String, at: Vector3, path: PackedVector3Array, level: float) -> Dictionary:
	if at == Vector3.ZERO:
		return ok()
	var main: Node = hand.main
	var sim = main.sim
	var sea: float = main.state.get("params", {}).get("ocean_level_m", 0.0)
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var values: Dictionary = hand.values
	match how:
		"raise", "lower":
			var up := how == "raise"
			var relief: Dictionary = main.state.get("relief", {})
			var limit: float = relief.get("max_height_m" if up else "max_depth_m", 1.0e9)
			if (sim.ground_height_m(at) if up else -sim.ground_height_m(at)) >= limit * AT_LIMIT:
				return no("Gravity lets the ground go no %s here." % ("higher" if up else "deeper"))
		"flatten":
			# Already so when a dab would move no sample by more than a little: the soft edge counts for less.
			var off := 0.0
			var angle: float = values["size"] / planet_km
			for d in _disc(at, angle):
				off = maxf(off, _weight(at.angle_to(d) / angle, values["edge"]) * absf(sim.ground_height_m(d) - level))
			if off < LEVEL_M:
				return already("This ground is already at that height.")
		"smooth":
			var low := 1.0e9
			var high := -1.0e9
			for d in _disc(at, values["size"] / planet_km):
				var h: float = sim.ground_height_m(d)
				low = minf(low, h)
				high = maxf(high, h)
			if high - low < LEVEL_M:
				return already("This ground is already smooth.")
		"basin":
			# In the sea a basin deepens the floor or opens a gulf: a real change, so it is not refused.
			if sim.water_at(at).has("lake_km2"):
				for d in _disc(at, 0.8 * values["area_km"] / planet_km):
					if not sim.water_at(d).has("lake_km2") and sim.ground_height_m(d) > sea:
						return ok()   # it reaches past the lake: the lake can grow
				return already("A lake already covers this spot.")
		"delta":
			if _disc(at, values["delta_km"] / planet_km).all(func(d): return sim.ground_height_m(d) > sea + 25.0):
				return no("No water within reach. A delta builds from a shore into the sea.")
		"weather":
			if _disc(at, values["area_km"] / planet_km).all(func(d): return sim.ground_height_m(d) <= sea):
				return no("This is all sea: there is no land to wear.")
		"river", "strait", "bridge", "valley", "ridge":
			return _course(hand, how, path, sea, planet_km)
		"deposit", "salt", "soil", "wild":
			if sim.ground_height_m(at) <= sea:
				return no("Natural riches are placed on land.")
			var kind: int = WorldHand.RESOURCE_KIND[how]
			var add: bool = not hand.flipped or how == "soil"
			var amount: float = (-values["soil"] if hand.flipped else values["soil"]) if how == "soil" else 0.0
			for e in main.craft.get("endowments", []):
				if int(e["kind"]) == kind and int(e["good"]) == hand.good() and bool(e["add"]) == add \
						and absf(float(e["amount"]) - amount) < 0.01 and _covers(e, at, values["riches_km"], planet_km):
					return already("That is already placed here." if add else "It is already taken away here.")
		"clear":
			for e in main.craft.get("endowments", []):
				if at.angle_to(e["direction"]) * planet_km < maxf(values["riches_km"], e["radius_km"]):
					return ok()
			return no("Nothing you placed lies here.")
		"lift":
			for e in main.state.get("shaping", {}).get("influences", []):
				if at.angle_to(e["direction"]) * planet_km < maxf(values["influence_km"], e["radius_km"]):
					return ok()
			return no("No influence reaches here.")
		"warmer", "cooler", "wetter", "drier":
			for e in main.state.get("shaping", {}).get("influences", []):
				if int(e["kind"]) == WorldHand.INFLUENCES[how] and float(e["share"]) > 0.95 \
						and float(e["strength"]) >= values["influence"] - 0.01 and _covers(e, at, values["influence_km"], planet_km):
					return already("This land is already %s, as strongly." % how)
	return ok()


# The whole of the new circle lies inside the one already there.
static func _covers(e: Dictionary, at: Vector3, radius_km: float, planet_km: float) -> bool:
	return at.angle_to(e["direction"]) * planet_km + radius_km <= float(e["radius_km"]) * 1.05


static func _course(hand: WorldHand, how: String, path: PackedVector3Array, sea: float, planet_km: float) -> Dictionary:
	var km := 0.0
	for i in path.size() - 1:
		km += path[i].angle_to(path[i + 1]) * planet_km
	if km < 20.0:
		return no("Draw at least 20 km of its course.")
	var sim = hand.main.sim
	var amount: float = hand.values[WorldHand.options_of(how)[1]]
	var samples: Array = []
	var passed := 0.0
	var leg := 0
	for i in PATH_SAMPLES + 1:
		var want := km * i / PATH_SAMPLES
		while leg < path.size() - 2 and passed + path[leg].angle_to(path[leg + 1]) * planet_km < want:
			passed += path[leg].angle_to(path[leg + 1]) * planet_km
			leg += 1
		var span := maxf(path[leg].angle_to(path[leg + 1]) * planet_km, 1e-6)
		samples.append(path[leg].slerp(path[leg + 1], clampf((want - passed) / span, 0.0, 1.0)))
	var heights: Array = samples.map(func(d): return sim.ground_height_m(d) - sea)
	match how:
		"river":
			var land := 0
			var wet := 0
			for i in samples.size():
				if heights[i] <= 0.0:
					continue
				land += 1
				var water: Dictionary = sim.water_at(samples[i])
				if water.get("river", false) or water.has("lake_km2"):
					wet += 1
			if land == 0:
				return no("This course is all sea. A river needs land.")
			if land >= 4 and wet >= ALONG_RIVER * land:
				return already("A river already runs along here.")
		"strait":
			if heights.all(func(h): return h <= -amount):
				return already("This is already open sea, at least that deep.")
		"bridge":
			if heights.all(func(h): return h >= amount):
				return already("This is already dry land, at least that high.")
	return ok()


# How strongly a brush of this hardness works at t (0 its centre, 1 its edge): the simulation's brush_weight.
static func _weight(t: float, hardness: float) -> float:
	var flat := 0.85 * clampf(hardness, 0.0, 1.0)
	if t <= flat:
		return 1.0
	return 0.5 * (1.0 + cos(PI * minf((t - flat) / (1.0 - flat), 1.0)))


# The centre and two rings of a circle of `angle` radians.
static func _disc(at: Vector3, angle: float) -> Array:
	var east := Vector3.UP.cross(at)
	east = east.normalized() if east.length() > 1e-4 else Vector3.RIGHT
	var north := at.cross(east)
	var out: Array = [at]
	for share in [0.45, 0.9]:
		for r in ROUND:
			var side: Vector3 = (east * r.x + north * r.y).normalized()
			out.append((at * cos(angle * share) + side * sin(angle * share)).normalized())
	return out
