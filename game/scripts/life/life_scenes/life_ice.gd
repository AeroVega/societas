# An ice age: a storm and what walks through it, the front of the ice standing over the land, and the valley
# it did not reach, where the living draw together.
extends LifeScene

const WALL := 5.4
const REFUGE := 10.8


func build() -> void:
	opens = LifeStage.SNOW
	closes = LifeStage.SNOW
	hear = [0.24, 0.0, 0.0, 0.0]
	turns = [{"at": REFUGE, "kind": LifeStage.SNOW}]
	_storm()
	_wall()
	_refuge()
	words = [[0.8, WALL, "The snow of one winter does not melt before the next"], [WALL, REFUGE, "It turns to ice, and the ice begins to move"],
		[REFUGE, INF, "Here the winters stay mild enough, and what can walk has come"]]


func _beast(coat: Material, plan: Dictionary) -> LifeGrazer:
	return beast("shaggy", coat, plan)


func _storm() -> void:
	var here := stage_set()
	var rise := func(x: float, z: float) -> float:
		return 0.28 * noise(x * 0.11, z * 0.14) + 0.05 * noise(x * 0.7, z * 0.35)
	sheet(rise, ground_mat(SNOW, [7, Color(0.70, 0.76, 0.84)], {"mixed": 0.4, "ripples": 0.8, "tile_m": 2.4, "patch_m": 2.4, "snow": 0.9}), 110.0, 150, Vector2(0, -8), 1.6)
	var coat := mat("life_coat", {"winter": 0.35, "tint": Color(1.15, 1.10, 1.08)})
	var herd: Array[LifeGrazer] = []
	for h in [[-4.5, -4.4, 9.0, 1.75, 0.0], [-0.6, -6.6, 11.5, 1.62, 1.9], [-5.4, -8.6, 13.5, 1.80, 3.1], [0.4, -10.8, 14.0, 1.66, 4.4], [-1.7, -4.9, 9.6, 0.95, 0.9], [-9.0, -13.0, 16.0, 1.75, 5.2]]:
		herd.append(_beast(coat, {"x": h[0], "z": h[1], "way": h[2], "size": h[3], "phase": h[4], "young": h[3] < 1.2, "going": 0.78}))
	var grey := {"zenith": Color(0.55, 0.61, 0.69), "horizon": Color(0.72, 0.77, 0.83), "haze_sun": Color(0.92, 0.90, 0.86), "toward_sun": LifeCasting.way(-35.0, 14.0), "sun_colour": Color(0.9, 0.9, 0.9),
		"sun_strength": 0.0, "cover": 0.0, "high_cover": 0.0, "thick": 1.0, "below": Color(0.7, 0.75, 0.8)}
	drift(6, 2600, {"room": Vector3(26, 5.5, 20), "middle": Vector3(0, 0, -5), "large": 0.0125, "colour": Color(0.96, 0.98, 1.0), "wind": Vector2(7.5, 1.2)})
	drift(6, 420, {"room": Vector3(9, 3.0, 5), "middle": Vector3(0, 0, 1.0), "large": 0.010, "colour": Color(1.0, 1.0, 1.0), "wind": Vector2(9.0, 1.0)})
	drift(7, 90, {"room": Vector3(44, 2.6, 34), "middle": Vector3(0, -0.2, -12), "large": 3.4, "colour": Color(0.78, 0.83, 0.89), "lit": Color(0.90, 0.93, 0.96), "wind": Vector2(5.0, 0.6), "dense": 0.34})
	tell(here, {"haze": Color(0.73, 0.78, 0.84), "haze_sun": Color(0.86, 0.87, 0.88), "haze_km": 0.055, "mist": 0.012, "mist_high": 2.0, "gust": 3.0})
	shot(0.0, {"look": {"sky": grey, "sun": [LifeCasting.way(-35.0, 24.0), Color(0.93, 0.95, 1.0), 0.38], "sky_light": 0.82, "ssao": 0.3, "shadow_m": 30.0, "saturation": 0.92, "blur": 0.09}, "fov": 36.0, "focus": 7.5, "deep": 0.5, "sway": 1.6,
		"eye": [[0.0, Vector3(3.6, 1.15, 2.6)], [6.2, Vector3(0.6, 1.25, 1.9)]], "at": [[0.0, Vector3(3.0, 1.15, -5.0)], [6.2, Vector3(-0.9, 1.20, -5.0)]],
		"step": func(u: float, d: float) -> void:
			for g in herd:
				g.move(u, d, rise)})


# The front of the ice, with those who live under it for a measure.
func _wall() -> void:
	var here := stage_set()
	facing = float(world["climb_at"])
	# With the sun to one side of it, or full on its face.
	var hour: Array = [[-62.0, 15.0, 0.34], [-138.0, 21.0, 0.16]][_one_of(2, 12)]
	var day := LifeCasting.air(world, hour[0], hour[1], 0.0, {"sky": {"cover": hour[2], "zenith": Color(0.22, 0.38, 0.62), "horizon": Color(0.74, 0.80, 0.86)}, "air": {"haze_km": 9.0, "mist": 0.0016, "mist_high": 9.0}})
	var front := func(x: float) -> float: return -74.0 - 14.0 * noise(x * 0.013, 3.0) - 0.0035 * x * x
	var rise := func(x: float, z: float) -> float:
		return 0.7 * noise(x * 0.045, z * 0.045) + 0.10 * noise(x * 0.3, z * 0.3) + 5.0 * smoothstep(20.0, 0.0, z - float(front.call(x))) * (0.3 + 0.7 * absf(noise(x * 0.05, 8.0)))
	sheet(rise, ground_mat(GRAVEL, [2, Color(0.30, 0.27, 0.23)], {"mixed": 0.42, "tile_m": 3.0, "patch_m": 6.0, "snow": 0.50}), 420.0, 170, Vector2(0, -40), 1.7)
	# Its face, in pillars and clefts; behind the brow the ice goes up and away.
	var tall := 34.0
	var nu := 420
	var nv := 34
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var col := PackedColorArray()
	var idx := PackedInt32Array()
	for i in nu:
		var x := lerpf(-230.0, 230.0, i / (nu - 1.0))
		var pillar := x * 0.16 + 2.0 * noise(x * 0.05, 11.0)
		var own := noise(floorf(pillar) * 7.7, 2.0)
		var inside := absf(fposmod(pillar, 1.0) * 2.0 - 1.0)
		var stands := (1.0 - pow(inside, 5.0)) * (0.62 + 0.5 * own)
		var top := tall * (0.86 + 0.30 * noise(x * 0.012, 5.0)) + 5.0 * own - 5.0 * pow(inside, 6.0)
		for j in nv:
			var u := j / (nv - 1.0)
			var y := 0.0
			var z: float = front.call(x)
			if u < 0.72:
				var k := u / 0.72
				y = top * k - 2.0
				z += 7.0 * stands * (0.7 + 0.5 * noise(x * 0.09, y * 0.11)) + 3.2 * noise(x * 0.03, y * 0.07) + 3.5 * (1.0 - k) * (1.0 - k)
			else:
				var k := (u - 0.72) / 0.28
				y = top - 2.0 + 85.0 * k * k + 3.0 * k
				z += 7.0 * stands * (0.7 + 0.5 * noise(x * 0.09, top * 0.11)) * (1.0 - k) - 720.0 * k * k - 6.0 * k
			pts.append(Vector3(x * (1.0 + 3.0 * maxf(u - 0.72, 0.0)), y, z))
			col.append(Color(clampf(stands, 0.0, 1.0), 0, 0))
	nrm.resize(pts.size())
	for i in nu:
		for j in nv:
			var l := pts[maxi(i - 1, 0) * nv + j]
			var r := pts[mini(i + 1, nu - 1) * nv + j]
			var a := pts[i * nv + maxi(j - 1, 0)]
			var b := pts[i * nv + mini(j + 1, nv - 1)]
			nrm[i * nv + j] = (r - l).cross(b - a).normalized()
			if i < nu - 1 and j < nv - 1:
				var k := i * nv + j
				idx.append_array([k, k + 1, k + nv, k + nv, k + 1, k + nv + 1])
	stand(_mesh(pts, nrm, idx, col), mat("life_ice", {"tall": tall}), Transform3D.IDENTITY)
	# What it has let fall.
	var bergs := mat("life_ice", {"tall": 6.0})
	var rock := mat("life_rock", {"snow": 0.55, "detail_m": 0.8, "tint": Color(0.8, 0.82, 0.85)})
	for i in 46:
		var x := _rng.randf_range(-90.0, 90.0)
		var z: float = float(front.call(x)) + _rng.randf_range(7.0, 34.0)
		var big := _rng.randf_range(0.6, 3.4) * (1.0 if i % 3 else 1.4)
		stand(LifeStage.model("pioneers", ["Rock_A", "Rock_B", "Rock_C"][i % 3]), bergs if i % 3 else rock, spot(x, z, float(rise.call(x, z)) - 0.2 * big, big, 0.6))
	var coat := mat("life_coat", {"winter": 0.3})
	var herd: Array[LifeGrazer] = []
	for i in 13:
		var z := -30.0 - 7.0 * noise(i * 3.1, 1.0) - 1.6 * (i % 3)
		herd.append(_beast(coat, {"x": -14.0 + 0.2 * i, "z": z, "way": 8.0 + 3.1 * i, "size": 1.0 if i % 5 == 3 else _rng.randf_range(1.6, 1.9), "phase": i * 1.3, "young": i % 5 == 3, "going": 0.85}))
	drift(6, 700, {"room": Vector3(60, 6.0, 50), "middle": Vector3(0, 0, -26), "large": 0.022, "colour": Color(0.98, 0.99, 1.0), "wind": Vector2(2.6, 1.6)})
	drift(7, 40, {"room": Vector3(150, 5.0, 40), "middle": Vector3(0, 0, -58), "large": 11.0, "colour": Color(0.74, 0.81, 0.89), "lit": Color(0.95, 0.94, 0.92), "wind": Vector2(2.2, 0.0), "dense": 0.20})
	tell(here, day["air"])
	shot(WALL, {"look": {"sky": day["sky"], "sun": day["sun"], "sky_light": 1.0, "fill": 0.06, "ssao": 1.2, "shadow_m": 170.0, "near": 0.3, "glow": 0.3}, "fov": [[0.0, 34.0], [6.0, 40.0]], "sway": 0.25,
		"eye": [[0.0, Vector3(8.0, 2.2, 4.0)], [6.4, Vector3(3.0, 9.0, 7.0)]], "at": [[0.0, Vector3(-4.0, 6.0, -40.0)], [6.4, Vector3(-3.0, 19.0, -60.0)]],
		"step": func(u: float, d: float) -> void:
			for g in herd:
				g.move(u, d, rise)})


# A valley the ice went round: running water, some green, trees that stand the snow.
func _refuge() -> void:
	var here := stage_set()
	facing = float(world["climb_at"])
	var hour: Array = [[48.0, 13.0, 0.010], [114.0, 21.0, 0.004]][_one_of(2, 13)]
	var day := LifeCasting.air(world, hour[0], hour[1], 0.0, {"sky": {"cover": 0.36}, "air": {"mist": hour[2], "mist_high": 1.8, "haze_km": 14.0}})
	var course := func(z: float) -> float: return 2.6 + 2.2 * sin(z * 0.11 + 0.4) + 0.05 * z
	var rise := func(x: float, z: float) -> float:
		var far: float = absf(x - float(course.call(z)))
		var h := 0.35 * noise(x * 0.09, z * 0.09) + 0.05 * noise(x * 0.6, z * 0.6)
		return h * smoothstep(0.6, 4.0, far) - 0.55 * (1.0 - smoothstep(0.5, 2.3, far)) + 0.10 + 0.012 * maxf(absf(x) - 14.0, 0.0) * maxf(absf(x) - 14.0, 0.0)
	sheet(rise, ground_mat(TURF, GRAVEL, {"mixed": 0.40, "tile_m": 1.8, "patch_m": 2.4, "snow": 0.44, "wet_below": -0.16}), 130.0, 210, Vector2(0, -14), 1.8)
	var lie := height_map(rise, 60.0, 512, Vector2(0, -18.0))
	lie.merge({"level": -0.20, "wash_high": 0.0})
	sheet(func(_x, _z): return 0.0, mat("life_water", {"shallow": Color(0.18, 0.32, 0.33), "deep_water": Color(0.03, 0.10, 0.13), "clear_m": 0.5, "wave_m": 0.35, "chop": 0.9, "flows": Vector2(0.10, 0.7), "foam": 0.0}), 60.0, 40, Vector2(0, -18))
	tell(here, lie)
	far_land(day["air"], {"near": 46.0, "whiten": 0.62, "steepest": 13.0})
	var leaf := leaf_mat({"snow": 0.55, "gust": 0.6})
	var clear := func(x: float, z: float) -> bool: return absf(x - float(course.call(z))) > 4.5 and absf(x) > 6.0
	trees(scatter(64, 20.0, 62.0, 1.0, 0.12, clear), leaf, rise, "LOD0", 0.92, true, false, "tree_conifer")
	var blades := mat("life_plant", {"size": 0.46, "dried": 0.45, "snow": 0.30, "wind": 0.8})
	var spots := {"Tuft_A": [], "Tuft_B": []}
	for i in 2600:
		var z := _rng.randf_range(-26.0, 5.0)
		var x := _rng.randf_range(-0.6, 0.6) * (9.0 - z)
		var far: float = absf(x - float(course.call(z)))
		if noise(x * 0.30, z * 0.30) < 0.02 + 0.12 * smoothstep(2.0, 9.0, far) or far < 1.0 or Vector2(x, z - 3.4).length() < 1.7:
			continue
		var which := "Tuft_A" if i % 3 != 0 else "Tuft_B"
		if spots[which].size() < 420:
			spots[which].append([spot(x, z, rise.call(x, z), _rng.randf_range(0.6, 1.2)), 0.0])
	for k in spots:
		strew(LifeStage.model("pioneers", k), blades, spots[k], k == "Tuft_A")
	var rock := mat("life_rock", {"detail_m": 0.5, "film": 0.3, "film_colour": Color(0.26, 0.28, 0.18), "film_other": Color(0.36, 0.28, 0.14), "snow": 0.55, "wet": 0.2})
	for i in 26:
		var z := _rng.randf_range(-24.0, 2.5)
		var side := -1.0 if i % 2 else 1.0
		var x: float = float(course.call(z)) + side * _rng.randf_range(0.8, 2.4)
		var big := _rng.randf_range(0.10, 0.55)
		stand(LifeStage.model("pioneers", ["Rock_A", "Rock_B", "Rock_C"][i % 3]), rock, spot(x, z, float(rise.call(x, z)) - 0.25 * big, big, 0.3))
	# Two kinds that would not meet elsewhere.
	var coat := mat("life_coat", {"winter": 0.55})
	var wool := mat("life_coat", {"winter": 0.15})
	var herd: Array[LifeGrazer] = []
	for h in [[-0.9, -5.2, 6.4, 1.70, 0.0], [-4.2, -8.4, 8.0, 1.62, 1.7], [-1.9, -3.7, 6.0, 0.92, 0.9], [7.6, -13.5, 7.0, 1.75, 2.6]]:
		herd.append(_beast(wool, {"x": h[0], "z": h[1], "way": h[2], "size": h[3], "phase": h[4], "young": h[3] < 1.2}))
	for h in [[-6.9, -12.0, 7.0, 1.0, 0.6, true], [-4.2, -13.8, 8.0, 0.93, 2.9, false], [-8.8, -15.5, 9.0, 0.96, 4.1, false], [1.0, -16.0, 9.0, 0.95, 5.0, false], [-2.4, -17.6, 10.0, 1.0, 1.1, true], [-5.2, -11.3, 7.0, 0.60, 3.3, false]]:
		herd.append(beast("grazers", coat, {"x": h[0], "z": h[1], "way": h[2], "size": h[3], "phase": h[4], "horned": h[5], "young": h[3] < 0.8}))
	drift(6, 320, {"room": Vector3(24, 6.0, 22), "middle": Vector3(0, 0, -8), "large": 0.012, "colour": Color(1.0, 1.0, 1.0), "wind": Vector2(0.55, 0.25)})
	drift(7, 26, {"room": Vector3(34, 0.8, 26), "middle": Vector3(3.0, -0.1, -16), "large": 2.6, "colour": day["air"]["haze"], "lit": Color(1.0, 0.92, 0.80), "wind": Vector2(0.25, 0.1), "dense": 0.18})
	tell(here, day["air"])
	shot(REFUGE, {"look": {"sky": day["sky"], "sun": day["sun"], "sky_light": 1.0, "fill": 0.10, "ssao": 0.35, "shadow_m": 60.0, "blur": 0.07, "glow": 0.35}, "fov": 40.0, "focus": 7.5, "deep": 0.7, "sway": 0.6, "still": 14.0, "again": 6.0,
		"eye": [[0.0, Vector3(3.2, 1.15, 5.6)], [6.0, Vector3(1.6, 1.30, 3.6)], [40.0, Vector3(-1.4, 1.45, 3.0)]], "at": [[0.0, Vector3(0.0, 1.3, -6.0)], [6.0, Vector3(-0.6, 1.25, -6.0)], [40.0, Vector3(-1.2, 1.25, -7.0)]],
		"step": func(u: float, d: float) -> void:
			for g in herd:
				g.move(u + 3.0 if not calm else maxf(u, 18.0), d, rise)})
