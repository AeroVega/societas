# Where the age of life's camera goes, chapter by chapter. Every place comes from the simulation's
# own chapters (state "eon.chapters", sim/ages.h: the cradle, the shallows, the shore, the land
# that grows, where the hard age struck and where life held, the first people's homeland); what is
# decided here is how it is flown, how fast the ages pass on the way and what light it is seen in.
#
# Fast camera, fast time; slow camera, intimate time: round the planet hundreds of millions of
# years go by, low over the land a few, and at the place itself the years stand still.
class_name LifePassages
extends RefCounted

const WORLD := 0
const FIRST_LIFE := 1
const OXYGEN := 2
const ASHORE := 3
const ROOTS := 4
const PRESSURE := 5
const PEOPLE := 6

const ORBIT := 1.25           # how far out the planet is circled (globe radii from the ground)
const ORBIT_TILT := 58.0      # low enough to keep the limb and the stars in the picture
const PACE := 0.46            # radians of the planet a second in the circling
const LEAVE := 1.75           # it starts down this far before the place (radians along the way)
const FOREST := [4, 8, 9, 13, 14]
const SEA_MYR := 95.0         # how long before the first steps ashore the sea is looked into
const GROW_MYR := 24.0        # a stand is grown this long after life reaches it (ages::kGreenYears, less a little)


# A passage's way down to a chapter: {flight, eon: [[t, million years]..], sun: [[t, azimuth
# from the heading, height]..], sun_rests: t, way: t its low flight begins (and its music, which is
# written to the times that follow: soundscape.gd CHAPTERS), arrive: t the title comes, close: t
# the close view opens or -1, close_to: t it ends or INF, ends: the place it comes down to, cues:
# [[t, what the music goes on to]..], early: [[t, how much of the air before oxygen]..]}. The close views' own times are in life_scenes/.
static func down_to(main: Node, chapter: Dictionary, before: Dictionary, from: Dictionary, shown_myr: float) -> Dictionary:
	var km := 1.0 / float(main.state["params"]["radius_km"])
	var place: Vector3 = chapter["place"]
	var myr: float = float(chapter["years"]) / 1e6
	var way := _way_in(main, chapter, from)
	var keys := [{"t": 0.0, "at": from["at"], "dist": from["dist"], "tilt": rad_to_deg(from["tilt"])}]
	# From wherever it is: swinging in over the start of the approach.
	var far := CameraRig._dangle(from["at"], _d(way[0]))
	var high: float = from["dist"] > 0.4
	var t := 0.0
	if high:
		t = clampf(1.5 + far * 1.15, 2.4, 5.2)
		var over := _toward(from["at"], _d(way[0]), 0.66)
		if not int(chapter["kind"]) in [WORLD, ROOTS]:
			over = _behind(over, way[0], way[1], far)   # (the forest's way in stays as it is)
		keys.append({"t": t * 0.62, "at": over, "dist": 0.42, "tilt": 44.0})
	else:
		t = clampf(1.2 + far * 3.0, 1.6, 6.0)
		if far > 0.02:
			keys.append({"t": t * 0.55, "at": _toward(from["at"], _d(way[0]), 0.55), "dist": maxf(from["dist"], minf(far * 1.1, 1.0)), "tilt": 46.0})
	var out := {"eon": [[0.0, shown_myr]], "sun": [[0.0, 70.0, 42.0]], "close": -1.0, "close_to": INF, "way": t if int(chapter["kind"]) != WORLD else 0.0, "ends": way[1]}
	match int(chapter["kind"]):
		WORLD:
			# What it is known by, one after another, and round between them.
			var seen := _sights(main, chapter, CameraRig._vec(from["at"]))
			var says := []
			out["arrive"] = t + 1.6
			keys.clear()
			keys.append({"t": 0.0, "at": from["at"], "dist": from["dist"], "tilt": rad_to_deg(from["tilt"])})
			var was: Vector3 = CameraRig._vec(from["at"])
			var high_was: float = from["dist"]
			t = 0.0
			for i in seen.size():
				var a: Vector3 = seen[i]["from"]
				var b: Vector3 = seen[i]["at"]
				var leg := was.angle_to(a)
				var takes := clampf(1.5 + leg * 1.2, 2.6, 5.0)
				keys.append({"t": t + takes * 0.55, "at": _behind(_toward(_d(was), _d(a), 0.6), a, b, leg), "dist": clampf(leg * 0.8, 0.10, 0.62) if i > 0 else minf(high_was, 0.5), "tilt": 44.0})
				t += takes
				var rise: Array = seen[i].get("high", [230.0, 150.0, 165.0])
				keys.append({"t": t, "at": a, "dist": rise[0] * km, "tilt": 23.0})
				keys.append({"t": t + 2.8, "at": a.slerp(b, 0.80), "dist": rise[1] * km, "tilt": 16.0})
				keys.append({"t": t + 5.2, "at": _on(b, a, b, 12.0 * km), "dist": rise[2] * km, "tilt": 17.0, "look": 26.0})
				says.append([t + 0.6, t + 5.8, seen[i]["says"]])
				t += 5.2
				was = _on(b, a, b, 12.0 * km)
			keys.append({"t": t + 2.6, "at": _on(was, seen[-1]["from"], was, 30.0 * km), "dist": 240.0 * km, "tilt": 24.0, "look": 50.0})
			out["eon"].append([t, myr])
			out["sun"].append([4.0, 118.0, 30.0])
			out["arrive"] = float(says[0][0])
			out["sights"] = says
		FIRST_LIFE:
			var shore: bool = int(chapter["detail"]) == 1
			keys.append({"t": t, "at": way[0], "dist": 70.0 * km, "tilt": 17.0})
			keys.append({"t": t + 3.0, "at": way[0].slerp(way[1], 0.72), "dist": 16.0 * km, "tilt": 13.0})
			keys.append({"t": t + 5.6, "at": way[0].slerp(way[1], 0.97), "dist": 3.2 * km, "tilt": 15.0 if shore else 22.0})
			keys.append({"t": t + 7.6, "at": way[1], "dist": 0.5 * km, "tilt": 24.0 if shore else 52.0})
			out["eon"].append([t + 5.0, myr])
			out["sun"].append([t, 150.0, 30.0])
			out["close"] = t + 6.7
			out["arrive"] = t + 8.6
			# Behind the close view it goes back to where the place is known by its shore.
			keys.append({"t": t + 13.0, "at": way[0].slerp(way[1], 0.965), "dist": 4.4 * km, "tilt": 15.0 if shore else 22.0})
			keys.append({"t": t + 24.0, "at": way[0].slerp(way[1], 0.965), "dist": 4.4 * km, "tilt": 15.0 if shore else 22.0})
		OXYGEN:
			keys.append({"t": t, "at": way[0], "dist": 120.0 * km, "tilt": 19.0})
			keys.append({"t": t + 3.6, "at": way[0].slerp(way[1], 0.75), "dist": 22.0 * km, "tilt": 14.0})
			keys.append({"t": t + 6.6, "at": way[1], "dist": 2.2 * km, "tilt": 16.0})
			keys.append({"t": t + 8.0, "at": _on(way[1], way[0], way[1], 1.2 * km), "dist": 2.6 * km, "tilt": 15.0})
			keys.append({"t": t + 24.6, "at": _on(way[1], way[0], way[1], 2.4 * km), "dist": 4.6 * km, "tilt": 15.0})
			# Up again, until the air itself is seen: the planet's edge with the day coming round it.
			keys.append({"t": t + 28.6, "at": _on(way[1], way[0], way[1], 60.0 * km), "dist": 160.0 * km, "tilt": 14.0})
			keys.append({"t": t + 33.5, "at": _on(way[1], way[0], way[1], 700.0 * km), "dist": 0.42, "tilt": 17.0})
			keys.append({"t": t + 38.5, "at": _on(way[1], way[0], way[1], 1100.0 * km), "dist": 0.58, "tilt": 20.0})
			out["eon"].append([t + 6.0, myr])
			out["early"] = [[t + 25.4, 0.45], [t + 32.5, 0.0]]
			out["sun"].append([t, 120.0, 30.0])
			out["sun"].append([t + 25.5, 60.0, 24.0])
			out["sun"].append([t + 37.5, 24.0, 14.0])
			out["close"] = t + 6.6
			out["close_to"] = t + 26.0
			out["arrive"] = t + 32.5
		ASHORE:
			# Down to the water's edge and under it: what the sea has made of life since, and then the way out.
			keys.append({"t": t, "at": way[0], "dist": 74.0 * km, "tilt": 19.0})
			keys.append({"t": t + 2.6, "at": way[0].slerp(way[1], 0.66), "dist": 22.0 * km, "tilt": 13.0})
			keys.append({"t": t + 4.9, "at": way[0].slerp(way[1], 0.965), "dist": 4.4 * km, "tilt": 12.0})
			keys.append({"t": t + 7.0, "at": way[1], "dist": 0.8 * km, "tilt": 10.0})
			keys.append({"t": t + 14.0, "at": way[0].slerp(way[1], 0.965), "dist": 4.4 * km, "tilt": 12.0})
			keys.append({"t": t + 40.0, "at": way[0].slerp(way[1], 0.965), "dist": 4.4 * km, "tilt": 12.0})
			out["eon"].append([t + 5.0, maxf(shown_myr, myr - SEA_MYR)])
			out["eon"].append([t + 16.0, maxf(shown_myr, myr - SEA_MYR * 0.5)])
			out["eon"].append([t + 24.6, myr])
			out["sun"].append([t, 112.0, 26.0])
			out["close"] = t + 5.6
			out["cues"] = [[t + 17.6, "ashore"]]
			out["arrive"] = t + 27.6
		ROOTS:
			var run := _run(main, chapter)
			var start: Vector3 = run["from"]
			var stop: Vector3 = run["to"]
			var there: float = run["arrives"]
			# High along the land as the green comes in over it, then down among it as it grows.
			keys.append({"t": t, "at": way[0], "dist": 330.0 * km, "tilt": 24.0})
			keys.append({"t": t + 5.2, "at": way[0].slerp(start, 0.80), "dist": 120.0 * km, "tilt": 16.0})
			keys.append({"t": t + 8.4, "at": _on(start, stop, start, 5.0 * km), "dist": 8.0 * km, "tilt": 13.0})
			keys.append({"t": t + 10.4, "at": start, "dist": 0.62 * km, "tilt": 15.0})
			keys.append({"t": t + 13.0, "at": start.slerp(stop, 0.20), "dist": 0.34 * km, "tilt": 16.0})
			keys.append({"t": t + 22.0, "at": start.slerp(stop, 0.90), "dist": 0.30 * km, "tilt": 15.0})
			keys.append({"t": t + 26.0, "at": stop, "dist": 0.62 * km, "tilt": 17.0, "look": 24.0})
			keys.append({"t": t + 31.0, "at": _on(stop, start, stop, 0.10 * km), "dist": 1.5 * km, "tilt": 19.0, "look": 58.0})
			out["eon"].append([t - 0.4, maxf(shown_myr, minf(run["first"] - 2.0, there - 8.0))])
			out["eon"].append([t + 9.6, maxf(shown_myr, there + 1.0)])
			out["eon"].append([t + 13.0, maxf(shown_myr, there + 6.0)])
			out["eon"].append([t + 24.0, minf(maxf(shown_myr, there + GROW_MYR + 1.0), myr)])
			out["eon"].append([t + 31.0, myr])
			out["sun"].append([t, 128.0, 30.0])
			out["sun"].append([t + 12.0, 142.0, 34.0])
			out["arrive"] = t + 25.0
		PRESSURE:
			keys.append({"t": t, "at": way[0], "dist": 0.16, "tilt": 30.0})
			var gap := _sea_between(main, way[0], way[1])
			var whole: float = (way[0] as Vector3).angle_to(way[1])
			if gap.y > 0.0 or whole > 1700.0 * km:
				# Two lands far apart: low over the first, up in one leap from which both can be seen,
				# and down on the second, near where life held on.
				var leaves := minf(260.0 * km / whole, 0.3)
				var lands := clampf(maxf(gap.y, 1.0 - 300.0 * km / whole), leaves + 0.2, 0.985)
				keys.append({"t": t + 3.8, "at": way[0].slerp(way[1], leaves), "dist": 58.0 * km, "tilt": 15.0})
				keys.append({"t": t + 6.6, "at": way[0].slerp(way[1], lerpf(leaves, lands, 0.55)), "dist": clampf(whole * 0.5, 0.09, 0.55), "tilt": 36.0})
				keys.append({"t": t + 9.8, "at": way[0].slerp(way[1], lands), "dist": 42.0 * km, "tilt": 14.0})
			else:
				keys.append({"t": t + 4.6, "at": way[0].slerp(way[1], 0.30), "dist": 62.0 * km, "tilt": 15.0})
				keys.append({"t": t + 9.6, "at": way[0].slerp(way[1], 0.90), "dist": 34.0 * km, "tilt": 13.0})
			keys.append({"t": t + 12.8, "at": way[1], "dist": 2.6 * km, "tilt": 13.0})
			keys.append({"t": t + 18.0, "at": _on(way[1], way[0], way[1], 1.0 * km), "dist": 0.8 * km, "tilt": 11.0, "look": 34.0})
			keys.append({"t": t + 31.0, "at": _on(way[1], way[0], way[1], 1.02 * km), "dist": 0.8 * km, "tilt": 11.0, "look": 34.0})
			out["eon"].append([t + 6.0, myr])
			out["sun"].append([t, 84.0, 24.0])
			out["close"] = t + 13.6
			out["arrive"] = t + 14.6
		PEOPLE:
			keys.append({"t": t, "at": way[0], "dist": 170.0 * km, "tilt": 20.0})
			keys.append({"t": t + 4.0, "at": way[0].slerp(way[1], 0.76), "dist": 30.0 * km, "tilt": 13.0})
			keys.append({"t": t + 7.6, "at": way[0].slerp(way[1], 0.975), "dist": 4.0 * km, "tilt": 13.0})
			keys.append({"t": t + 10.4, "at": way[1], "dist": 0.7 * km, "tilt": 12.0})
			keys.append({"t": t + 30.45, "at": _on(way[1], way[0], way[1], 0.05 * km), "dist": 0.7 * km, "tilt": 11.0})
			# And out again to the land they will know (main.gd come_down's view).
			keys.append({"t": t + 33.95, "at": _on(way[1], way[0], way[1], 0.2 * km), "dist": 1.0 * km, "tilt": 15.0})
			keys.append({"t": t + 41.45, "at": place, "dist": main.LAND_DIST, "tilt": rad_to_deg(CameraRig.auto_tilt(main.LAND_DIST))})
			out["eon"].append([t + 7.0, myr])
			out["sun"].append([t, 118.0, 30.0])
			out["sun"].append([t + 8.4, 118.0, 16.0])
			out["sun"].append([t + 32.45, 118.0, 16.0])
			out["sun"].append([t + 39.45, 128.0, 42.0])
			out["sights"] = [[t + 34.45, INF, "The land they will know"]]
			out["close"] = t + 9.4
			out["close_to"] = t + 33.45
			out["arrive"] = t + 12.6
	out["flight"] = LifeFlight.new().lay(main, keys, from, LifeFlight.HZ, false, float(out["way"]) if int(chapter["kind"]) == ROOTS else INF)
	out["seconds"] = float(keys[-1]["t"])
	out["sun_rests"] = float(out["arrive"]) - 1.0 if int(chapter["kind"]) != OXYGEN else INF
	return out


# Up from the last place and round the planet, until the next chapter is there. It goes the long
# way round, so that the whole world turns below on the way, and keeps on round if it must wait.
static func round_to(next: Dictionary, from: Dictionary, main: Node) -> Dictionary:
	var to: Vector3 = next.get("from", next.get("place", Vector3.UP)) if not next.is_empty() else -CameraRig._vec(from["at"])
	var at: PackedFloat64Array = from["at"]
	var ahead := RegionView.frame_at(CameraRig._vec(at))
	var way: Vector3 = (ahead[1] as Vector3) * cos(from["heading"]) + (ahead[2] as Vector3) * sin(from["heading"])
	var goal := _d(to)
	var angle := CameraRig._dangle(at, goal)
	var axis := CameraRig._dcross(at, goal)
	if CameraRig._dlen(axis) < 0.02:
		axis = CameraRig._dvec(CameraRig._vec(at).cross(way))
	axis = CameraRig._dnorm(axis)
	var total := angle
	if angle < 3.3:   # always more than half round: the near side is left behind
		axis = CameraRig._dscale(axis, -1.0)
		total = TAU - angle
	var lift := 2.9
	var keys := [{"t": 0.0, "at": at, "dist": from["dist"], "tilt": rad_to_deg(from["tilt"])}]
	var gone := 0.0
	# It rises along the way it was looking, then swings into the circle.
	keys.append({"t": lift * 0.52, "at": CameraRig._drotate(at, axis, 0.055), "dist": maxf(0.16, minf(from["dist"], 0.9)), "tilt": 30.0})
	gone = 0.62
	keys.append({"t": lift, "at": CameraRig._drotate(at, axis, gone), "dist": ORBIT * 0.84, "tilt": ORBIT_TILT - 6.0})
	var t := lift
	while t < 60.0:
		t += 1.0
		gone += PACE
		keys.append({"t": t, "at": CameraRig._drotate(at, axis, gone), "dist": ORBIT, "tilt": ORBIT_TILT})
	# The land that will be seen turning green is still bare when the way down begins.
	var until := INF
	if not next.is_empty() and int(next["kind"]) == ROOTS:
		var run := _run(main, next)
		until = minf(run["first"] - 2.0, run["arrives"] - 8.0)
	var flight := LifeFlight.new().lay(main, keys, from, 15.0, true)
	return {"flight": flight, "until": until, "leave": lift + maxf((total - 0.62 - LEAVE) / PACE, 0.6), "turn": TAU / PACE, "seconds": t}


# --- Helpers -------------------------------------------------------------------------------

static func _d(v: Vector3) -> PackedFloat64Array:
	return CameraRig._dnorm(CameraRig._dvec(v))


static func _toward(a: PackedFloat64Array, b: PackedFloat64Array, s: float) -> PackedFloat64Array:
	return CameraRig._dslerp(a, b, s)


# A point `far` (radians) on from `at`, in the direction of the way from `a` to `b`.
static func _on(at: Vector3, a: Vector3, b: Vector3, far: float) -> Vector3:
	var axis := a.cross(b)
	if axis.length() < 1e-9:
		axis = at.cross(Vector3.UP)
	return at.rotated(axis.normalized(), far)


# A point on the way in to `a`, moved round behind it as seen from `b`: the camera then comes over `a` already
# going the way it will go on, and does not run past it and turn on the spot.
static func _behind(over: PackedFloat64Array, a: Vector3, b: Vector3, far: float) -> PackedFloat64Array:
	return _d(_on(CameraRig._vec(over).slerp(a, 0.35).normalized(), b, a, clampf(far * 0.3, minf(0.08, far), 0.5)))


# The approach: where the low flight begins and where it ends. The chapter says over what ground;
# the way is kept long enough to fly and short enough to see.
static func _way_in(main: Node, chapter: Dictionary, from: Dictionary) -> Array:
	var km := 1.0 / float(main.state["params"]["radius_km"])
	var place: Vector3 = (chapter["place"] as Vector3).normalized()
	var start: Vector3 = (chapter["from"] as Vector3).normalized()
	var lengths := {WORLD: [260.0, 900.0], FIRST_LIFE: [240.0, 420.0], OXYGEN: [420.0, 900.0], ASHORE: [110.0, 190.0],
		ROOTS: [500.0, 1600.0], PRESSURE: [500.0, 12000.0], PEOPLE: [420.0, 900.0]}
	var least: float = lengths[int(chapter["kind"])][0] * km
	var most: float = lengths[int(chapter["kind"])][1] * km
	var end := place
	match int(chapter["kind"]):
		FIRST_LIFE:
			if int(chapter["detail"]) == 1:
				# In from the open sea to the water's edge.
				start = (chapter["to"] as Vector3).normalized()
				end = _shallows(main, _waterline(main, place, start), start)
		ASHORE:
			end = _waterline(main, place, start)
	var far := start.angle_to(end)
	if far < 1e-6:
		start = _on(end, CameraRig._vec(from["at"]), end, -least)
		far = least
	var want := clampf(far, least, most)
	start = _on(end, start, end, -want)
	return [start, end]


# The last point of the land before the sea, on the way from land to sea: the first water met.
static func _waterline(main: Node, land: Vector3, sea: Vector3) -> Vector3:
	var a := 0.0
	var b := 1.0
	for round in 2:
		var dirs := PackedVector3Array()
		for i in 129:
			dirs.append(land.slerp(sea, lerpf(a, b, i / 128.0)).normalized())
		var heights: PackedFloat32Array = main.sim.drawn_heights(dirs)
		var ashore := -1
		for i in heights.size():
			if heights[i] > 0.0:
				ashore = i
			elif ashore >= 0:
				break
		if ashore < 0:
			break
		var step := (b - a) / 128.0
		a += step * ashore
		b = minf(a + step, 1.0)
	return land.slerp(sea, a).normalized()


# The widest stretch of sea on a way over land, as shares of the way: where it begins and ends
# ((0, 0) where there is none wide enough to bore a traveller).
static func _sea_between(main: Node, a: Vector3, b: Vector3) -> Vector2:
	var dirs := PackedVector3Array()
	for i in 97:
		dirs.append(a.slerp(b, i / 96.0).normalized())
	var heights: PackedFloat32Array = main.sim.drawn_heights(dirs)
	var best := Vector2i.ZERO
	var from := -1
	for i in heights.size():
		if heights[i] >= 0.0:
			from = -1
			continue
		if from < 0:
			from = i
		if i - from > best.y - best.x:
			best = Vector2i(from, i)
	return Vector2(best) / 96.0 if best.y - best.x > 20 else Vector2.ZERO


# Out from the water's edge to where the water is over a swimmer's head and stays so: the camera
# goes under here, with water before it and the land beyond.
static func _shallows(main: Node, edge: Vector3, sea: Vector3) -> Vector3:
	var km := 1.0 / float(main.state["params"]["radius_km"])
	var dirs := PackedVector3Array()
	for i in 100:
		dirs.append(_on(edge, edge, sea, i * 0.3 * km))
	var heights: PackedFloat32Array = main.sim.drawn_heights(dirs)
	var deep := 0
	for i in heights.size():
		deep = deep + 1 if heights[i] < -4.0 else 0
		if deep == 5:
			return dirs[i]
	return edge


# Life's arrival at a place, million years of the planet's age (INF where it never comes).
static func arrival(main: Node, at: Vector3, f_tex := PackedByteArray()) -> float:
	var cell: int = main.sim.cell_at(at)
	var f: PackedByteArray = f_tex if not f_tex.is_empty() else main.sim.get_texture_f()
	if cell < 0 or cell * 4 + 1 >= f.size():
		return INF
	var code := f[cell * 4] * 256 + f[cell * 4 + 1]
	return INF if code >= 65535 else code / float(SimCore.society_rules()["arrival_per_myr"])


# The rivers within `far` of a place that are wide enough to see: [[from, to]..].
static func _waters(main: Node, place: Vector3, far: float) -> Array:
	var rivers: Dictionary = main.sim.get_rivers()
	var from: PackedVector3Array = rivers["from"]
	var to: PackedVector3Array = rivers["to"]
	var flow: PackedFloat32Array = rivers["flow_km3"]
	var out := []
	for i in flow.size():
		if flow[i] > 3.0 and from[i].angle_to(place) < far:
			out.append([from[i].normalized(), to[i].normalized()])
	return out


# How far a point lies from the way between two others (radians).
static func _beside(at: Vector3, a: Vector3, b: Vector3) -> float:
	var way := b - a
	var u := clampf((at - a).dot(way) / maxf(way.length_squared(), 1e-18), 0.0, 1.0)
	return at.distance_to(a + way * u)


# What the player will know the world by: the last things that befell it where one can still see them
# (its own story: craters, volcanoes, straits), its greatest river's mouth, and its highest ground.
# Three at most, each {at, from: where the way to it begins, says}, in the order they are flown.
static func _sights(main: Node, chapter: Dictionary, start: Vector3) -> Array:
	var km := 1.0 / float(main.state["params"]["radius_km"])
	var level: float = float(main.state["params"]["ocean_level_m"])
	var found := []
	var story: Array = main.sim.get_craft().get("story", [])
	for i in range(story.size() - 1, -1, -1):
		var e: Dictionary = story[i]
		if found.size() >= 2 or not e["placed"]:
			continue
		var at: Vector3 = (e["direction"] as Vector3).normalized()
		if main.sim.ground_height_m(at) < level + 10.0 or found.any(func(s): return at.angle_to(s["at"]) < 700.0 * km):
			continue
		found.append({"at": at, "says": e["title"]})
	var rivers: Dictionary = main.sim.get_rivers()
	var flow: PackedFloat32Array = rivers["flow_km3"]
	var best := -1
	for i in flow.size():
		if main.sim.ground_height_m(rivers["to"][i]) <= level and (best < 0 or flow[i] > flow[best]):
			best = i
	if best >= 0:
		var at: Vector3 = (rivers["from"][best] as Vector3).normalized()
		if not found.any(func(s): return at.angle_to(s["at"]) < 700.0 * km):
			# In from the sea over its mouth, and up along it.
			var up := _upstream(rivers, best, 130.0 * km)
			found.append({"at": up, "from": _on(at, up, at, 90.0 * km), "says": "The greatest river, up from the sea", "high": [120.0, 62.0, 84.0]})
	var crag := _mountains(main)
	if found.size() < 3 and not crag.is_empty() and not found.any(func(s): return (crag["at"] as Vector3).angle_to(s["at"]) < 700.0 * km):
		found.append({"at": crag["at"], "says": "Its boldest mountains, %s m above the sea" % Game._thousands(crag["high"]), "high": [190.0, 92.0, 120.0]})
	if found.is_empty():
		found.append({"at": (chapter["place"] as Vector3).normalized(), "says": "Its highest ground"})
	# The nearest first; each is come at from where the one before lies.
	var out := []
	var here := start
	while not found.is_empty():
		found.sort_custom(func(a, b): return here.angle_to(a["at"]) < here.angle_to(b["at"]))
		var s: Dictionary = found.pop_front()
		if not s.has("from"):
			s["from"] = _on(s["at"], here if here.angle_to(s["at"]) > 1e-4 else Vector3.UP, s["at"], -300.0 * km)
		out.append(s)
		here = s["at"]
	return out


# So far up a river from where edge `i` (state of SimCore.get_rivers) carries it to the sea, by its largest branch.
static func _upstream(rivers: Dictionary, i: int, far: float) -> Vector3:
	var from: PackedVector3Array = rivers["from"]
	var to: PackedVector3Array = rivers["to"]
	var flow: PackedFloat32Array = rivers["flow_km3"]
	var mouth := from[i]
	var at := i
	for step in 12:
		if from[at].angle_to(mouth) >= far:
			break
		var next := -1
		for k in to.size():
			if to[k] == from[at] and (next < 0 or flow[k] > flow[next]):
				next = k
		if next < 0:
			break
		at = next
	return from[at].normalized() if at != i else (from[i] * 2.0 - to[i]).normalized()


# Where the land climbs the most within a day's walk, clear of the ice: {at, high: metres above the sea}.
static func _mountains(main: Node) -> Dictionary:
	const LOOK := 9000
	const ROUND := 8
	var km := 1.0 / float(main.state["params"]["radius_km"])
	var dirs := PackedVector3Array()
	for i in LOOK:
		var y := 1.0 - 2.0 * (i + 0.5) / LOOK
		var a := i * 2.399963
		dirs.append(Vector3(cos(a) * sqrt(1.0 - y * y), y, sin(a) * sqrt(1.0 - y * y)))
	var h: PackedFloat32Array = main.sim.map_samples(dirs, true).get("height_m", PackedFloat32Array())   # above the sea
	if h.size() != LOOK:
		return {}
	var order := range(LOOK).filter(func(i): return h[i] > 700.0)
	order.sort_custom(func(a, b): return h[a] > h[b])
	order = order.slice(0, 260)
	var near := PackedVector3Array()
	for i: int in order:
		var f := RegionView.frame_at(dirs[i])
		for k in ROUND * 2:
			var a := TAU * k / ROUND
			var far := (45.0 if k < ROUND else 110.0) * km
			near.append(((f[0] as Vector3) + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * far).normalized())
	var around: Dictionary = main.sim.map_samples(near, true)
	var nh: PackedFloat32Array = around.get("height_m", PackedFloat32Array())
	var best := {}
	var most := 0.0
	for n in order.size():
		var top := h[order[n]]
		var low := top
		var where: Vector3 = dirs[order[n]]
		for k in ROUND * 2:
			var v := maxf(nh[n * ROUND * 2 + k], 0.0)
			low = minf(low, v)
			if v > top:
				top = v
				where = near[n * ROUND * 2 + k]
		var ice: float = main.sim.cell_info(main.sim.cell_at(where)).get("ice", 0.0)
		var climb := (top - low) * (1.0 - 0.8 * ice) * (1.15 if low <= 0.0 else 1.0)
		if climb > most:
			most = climb
			best = {"at": where, "high": top}
	return best


# The low flight's own line: some kilometres near the chapter's place, over rolling ground with the
# most to see growing on it. All dry land, no steep walls, and life there by the chapter's end.
const RUN_KM := 5.0
static var _run_known := {}


static func _run(main: Node, chapter: Dictionary) -> Dictionary:
	var key := hash([main.state.get("planet_serial", 0), main.state.get("terrain_serial", 0), chapter["years"], chapter["place"]])
	if _run_known.get("key", 0) != key:
		_run_known = {"key": key, "run": _find_run(main, chapter)}
	return _run_known["run"]


static func _find_run(main: Node, chapter: Dictionary) -> Dictionary:
	var km := 1.0 / float(main.state["params"]["radius_km"])
	var place: Vector3 = (chapter["place"] as Vector3).normalized()
	var a: Vector3 = (chapter["from"] as Vector3).normalized()
	var b: Vector3 = (chapter["to"] as Vector3).normalized()
	var level: float = float(main.state["params"]["ocean_level_m"])
	var ground: Dictionary = {}
	var myr: float = float(chapter["years"]) / 1e6
	var along := a.cross(b).normalized() if a.cross(b).length() > 1e-9 else place.cross(Vector3.UP).normalized()
	var best := {}
	var best_score := -INF
	var f: PackedByteArray = main.sim.get_texture_f()
	var per: float = SimCore.society_rules()["arrival_per_myr"]
	var dirs := PackedVector3Array()
	var tries := []
	for side in range(-6, 7):
		for on in range(-6, 7):
			var mid := place.rotated(along, on * 9.0 * km)
			mid = (mid + along * side * 9.0 * km).normalized()
			for turn in 3:
				var axis := along.rotated(mid, (turn - 1) * 0.5).normalized()
				tries.append([mid, axis])
				for i in 15:
					dirs.append(mid.rotated(axis, (i / 14.0 - 0.5) * RUN_KM * km))
	var pts: PackedVector3Array = main.sim.surface_points(Vector3.UP, 0.0, dirs, RegionView.EXAGGERATION, true)
	var ms: Dictionary = main.sim.map_samples(dirs, false)
	var cells: PackedInt32Array = ms.get("cells", PackedInt32Array())
	var b_tex: PackedByteArray = main.sim.get_texture_b()
	var waters := _waters(main, place, 150.0 * km)
	for n in tries.size():
		var lo := INF
		var hi := -INF
		var steep := 0.0
		var plants := 0.0
		var last := 0.0
		var late := 0.0
		var ok := true
		for i in 15:
			var k: int = n * 15 + i
			var h := (pts[k].length() - 1.0) / (km * 0.001) / RegionView.EXAGGERATION if pts.size() == dirs.size() else 1.0
			if h < 6.0:
				ok = false
				break
			lo = minf(lo, h)
			hi = maxf(hi, h)
			if i > 0:
				steep = maxf(steep, absf(h - last))
			last = h
			if k < cells.size() and cells[k] >= 0 and cells[k] * 4 + 2 < f.size():
				var code := f[cells[k] * 4] * 256 + f[cells[k] * 4 + 1]
				if code >= 65535 or code / per > myr - 20.0:
					ok = false
					break
				late = maxf(late, code / per)
				var biome := int(round(b_tex.decode_half(cells[k] * 8)))
				plants += (1.0 if biome in FOREST else 0.35) * (0.4 + f[cells[k] * 4 + 2] / 255.0)
		if not ok:
			continue
		var score := plants / 15.0 + 0.5 * smoothstep(8.0, 90.0, hi - lo) - maxf(hi - lo - 220.0, 0.0) / 200.0 - steep / 90.0 - (tries[n][0] as Vector3).angle_to(place) / km / 300.0
		# A river in the picture: beside the way, a little beyond its end.
		var ahead := _on(dirs[n * 15 + 14], dirs[n * 15], dirs[n * 15 + 14], 2.5 * km)
		var off := INF
		for w in waters:
			off = minf(off, _beside(ahead, w[0], w[1]) / km)
		score += 0.55 * (1.0 - smoothstep(1.5, 7.0, off))
		if score > best_score:
			best_score = score
			best = {"from": dirs[n * 15], "to": dirs[n * 15 + 14], "arrives": late, "relief_m": hi - lo}
	if best.is_empty():
		best = {"from": place.rotated(along, -RUN_KM * 0.5 * km), "to": place.rotated(along, RUN_KM * 0.5 * km),
			"arrives": minf(arrival(main, place, f), myr - 25.0), "relief_m": 0.0}
	best["first"] = minf(arrival(main, a, f), best["arrives"])
	return best
