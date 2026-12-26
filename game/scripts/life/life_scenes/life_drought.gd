# A drought: a lake that goes, those who cross what it leaves, and the last water, where all of them meet.
# In a cold land it is wind and dust under a pale sky and the beasts of the cold; in a warm one the sun.
extends LifeScene

const CROSS := 5.4
const LAST := 10.8

var _cold := false


func build() -> void:
	_cold = part["make"] == "cold"
	opens = LifeStage.DUST
	closes = LifeStage.DUST
	hear = [0.16, 0.0, 0.0, 0.0]
	turns = [{"at": LAST, "kind": LifeStage.DUST}]
	if _cold:
		matter = {LifeStage.DUST: [Color(0.80, 0.77, 0.72), Color(0.46, 0.43, 0.40)]}
	_pan()
	_crossing()
	_water()
	words = [[0.8, CROSS, "The rains fail, and the lakes go first"], [CROSS, LAST, "What lived by them has to find another"],
		[LAST, INF, "Here the rain still comes, and what can walk has come"]]


func _day(azimuth: float, high: float, dust: float) -> Dictionary:
	var pale := Color(0.86, 0.77, 0.62) if not _cold else Color(0.80, 0.79, 0.77)
	return LifeCasting.air(world, azimuth, high, 0.0, {
		"sky": {"cover": 0.10, "high_cover": 0.16 if not _cold else 0.45, "horizon": pale, "zenith": Color(0.26, 0.44, 0.68) if not _cold else Color(0.42, 0.52, 0.64), "thick": 0.55},
		"air": {"haze": pale, "haze_km": 6.0, "mist": dust, "mist_high": 3.0}})


func _pan() -> void:
	var here := stage_set()
	facing = float(world["climb_at"])
	var day := _day(-46.0, 38.0, 0.0012)
	var rise := func(x: float, z: float) -> float:
		var r := Vector2(x * 0.62 - 1.0, z + 14.0).length()
		return 0.05 * noise(x * 0.16, z * 0.16) + 0.012 * noise(x * 0.8, z * 0.8) - 0.10 + 0.10 * smoothstep(3.0, 20.0, r) + 0.95 * smoothstep(20.0, 46.0, r) + 0.6 * noise(x * 0.05, z * 0.05) * smoothstep(20.0, 34.0, r)
	var silt: Array = [6, Color(0.50, 0.41, 0.30)] if not _cold else [6, Color(0.46, 0.44, 0.41)]
	var pan := ground_mat(silt, [2, Color(0.44, 0.35, 0.25)] if not _cold else [2, Color(0.40, 0.38, 0.35)], {"mixed": 0.36, "tile_m": 1.9, "patch_m": 3.0, "cracked": 0.0, "crack_m": 0.62})
	sheet(rise, pan, 150.0, 220, Vector2(0, -16), 1.8)
	var lie := height_map(rise, 70.0, 512, Vector2(0, -14.0))
	lie.merge({"wash_high": 0.0, "level": 0.0})
	sheet(func(_x, _z): return 0.0, mat("life_water", {"shallow": Color(0.36, 0.30, 0.19) if not _cold else Color(0.32, 0.33, 0.31), "deep_water": Color(0.10, 0.13, 0.11), "clear_m": 0.10, "wave_m": 0.35, "chop": 0.13, "foam": 0.0}), 70.0, 60, Vector2(0, -14))
	tell(here, lie)
	far_land(day["air"], {"near": 70.0, "parch": 0.85, "steepest": 8.0})
	var dead := leaf_mat({"bare": 1.0, "dried": 1.0, "bark": Color(0.42, 0.36, 0.30), "gust": 0.3})
	var bank := []
	for i in 26:
		var a := _rng.randf_range(-1.15, 1.15)
		var r := _rng.randf_range(24.0, 52.0)
		bank.append(Vector2(sin(a) * r * 1.3 + 1.0, -cos(a) * r * 0.9 - 12.0))
	trees(bank, dead, rise, "LOD0", 0.8, true, true)
	trees([Vector2(-7.5, -15.0), Vector2(9.0, -19.0)], dead, rise, "LOD0", 0.62, true, true)
	grass(260, rise, {"dried": 1.0, "wind": 1.2}, 60.0, 0.6, 0.0, func(x, z): return Vector2(x * 0.62 - 1.0, z + 14.0).length() > 19.0)
	var stone := mat("life_rock", {"detail_m": 0.5, "tint": Color(1.0, 0.92, 0.80)})
	rocks(16, stone, rise, 0.12, 0.9, func(i): return Vector2(_rng.randf_range(2.0, 17.0) * (1 if i % 2 == 0 else -1), _rng.randf_range(-30, -5.0)) if i > 2 else Vector2([-3.4, 2.7, 1.5][i], [-3.6, -4.6, 0.3][i]))
	# What did not get away: ribs and horns of one, half sunk.
	var bone := mat("life_rock", {"tint": Color(0.98, 0.89, 0.74), "detail_m": 0.3})
	var at := Vector3(-0.95, 0, -1.7)
	at.y = float(rise.call(at.x, at.z)) - 0.03
	var lies := Basis(Vector3.UP, 0.5)
	for i in 9:
		var arc := PackedVector3Array()
		var tall := 0.36 * sin(PI * (i + 1.9) / 11.5) + 0.03
		var ends: float = [1.9, 2.15, 2.05, 1.05, 2.2, 1.95, 2.1, 0.7, 1.7][i]
		for k in 11:
			var w := k / 10.0 * ends
			arc.append(Vector3(i * 0.088 - 0.07 * sin(w) * (0.6 + 0.1 * i), sin(w) * tall, (1.0 - cos(w)) * tall * 0.66))
		stand(tube(arc, func(u: float) -> float: return 0.0165 * (1.0 - 0.72 * u), 7), bone, Transform3D(lies * Basis(Vector3.RIGHT, _rng.randf_range(-0.12, 0.10)), at))
	var spine := PackedVector3Array()
	for k in 60:
		spine.append(Vector3(-0.62 + k * 0.0235, 0.015 + 0.02 * sin(k * 0.14), 0.05 * sin(k * 0.09)))
	stand(tube(spine, func(u: float) -> float: return 0.016 + 0.016 * absf(sin(u * 46.0)), 7), bone, Transform3D(lies, at))
	var skull := PackedVector3Array()
	for k in 9:
		skull.append(Vector3(-0.86 - 0.040 * k, 0.055 - 0.004 * k, 0.10 + 0.012 * k))
	stand(tube(skull, func(u: float) -> float: return 0.030 + 0.034 * sin(PI * clampf(0.35 + 0.62 * u, 0.0, 1.0)) - 0.010 * u, 10), bone, Transform3D(lies, at))
	for side: float in [-1.0, 1.0]:
		var horn := PackedVector3Array()
		for k in 11:
			var w := k / 10.0
			horn.append(Vector3(-0.88 + 0.30 * w * w, 0.09 + 0.33 * sin(w * 1.9), 0.10 + side * (0.045 + 0.10 * w)))
		stand(tube(horn, func(u: float) -> float: return 0.017 * (1.0 - 0.88 * u), 8), mat("life_rock", {"tint": Color(0.42, 0.37, 0.31), "detail_m": 0.2}), Transform3D(lies, at))
	drift(7, 24, {"room": Vector3(70, 2.0, 40), "middle": Vector3(0, 0, -30), "large": 5.0, "colour": day["air"]["haze"], "lit": Color(0.95, 0.86, 0.70), "wind": Vector2(1.6 if not _cold else 4.0, 0.2), "dense": 0.16})
	tell(here, day["air"])
	var look := {"sky": day["sky"], "sun": day["sun"], "sky_light": 0.95, "fill": 0.08, "ssao": 0.2, "shadow_m": 45.0, "blur": 0.08, "glow": 0.3}
	shot(0.0, {"look": look, "fov": 44.0, "focus": 3.4, "deep": 1.4, "sway": 0.4, "still": 5.0,
		"eye": [[0.0, Vector3(0.9, 0.85, 3.2)], [6.0, Vector3(0.35, 0.42, 1.6)]], "at": [[0.0, Vector3(-0.1, 0.10, -4.0)], [6.0, Vector3(-0.3, 0.16, -5.0)]],
		"step": func(u: float, _d: float) -> void:
			# A season in five seconds.
			var gone := smoothstep(0.5, 5.0, u)
			tell(here, {"level": lerpf(0.045, -0.135, gone)})
			pan.set_shader_parameter("cracked", smoothstep(0.25, 0.95, gone))
			var later := look.duplicate(true)
			later["sky"]["race"] = 0.10 * gone
			var toward := LifeCasting.way(lerpf(-60.0, -18.0, gone), lerpf(26.0, 52.0, gone))
			later["sky"]["toward_sun"] = toward
			later["sun"][0] = toward
			relight(later)})


func _crossing() -> void:
	var here := stage_set()
	facing = float(world["land_at"])
	var day := _day(20.0, 11.0 if not _cold else 16.0, 0.010 if not _cold else 0.018)
	var rise := func(x: float, z: float) -> float:
		return 0.22 * noise(x * 0.07, z * 0.09) + 0.03 * noise(x * 0.6, z * 0.6)
	sheet(rise, ground_mat([6, Color(0.52, 0.42, 0.30)] if not _cold else [2, Color(0.47, 0.44, 0.39)], [1, Color(0.56, 0.46, 0.31)], {"mixed": 0.40, "tile_m": 2.0, "patch_m": 3.2, "cracked": 0.55, "crack_m": 0.7}), 130.0, 130, Vector2(0, -14), 1.6)
	far_land(day["air"], {"near": 60.0, "parch": 0.9, "steepest": 8.0})
	trees(scatter(12, 34.0, 80.0, 0.7), leaf_mat({"bare": 1.0, "dried": 1.0, "bark": Color(0.36, 0.30, 0.25)}), rise, "LOD0", 0.8, true, true)
	grass(150, rise, {"dried": 1.0, "wind": 1.8 if _cold else 1.0}, 40.0, 0.6, 0.12)
	var family := "shaggy" if _cold else "grazers"
	var coat := mat("life_coat", {"gaunt": 1.0 if not _cold else 0.5, "tint": Color(0.95, 0.88, 0.80)})
	var herd: Array[LifeGrazer] = []
	for i in 11:
		var young := i in [2, 7]
		var grown := _rng.randf_range(0.92, 1.05) * (1.7 if _cold else 1.0)
		herd.append(beast(family, coat, {"x": -6.0, "z": -7.0 - 1.1 * (i % 4) - 0.25 * i, "way": 3.6 + (1.75 if not _cold else 2.9) * i, "size": grown * (0.62 if young else 1.0), "phase": i * 1.7, "young": young, "horned": i % 3 == 0, "going": 0.62 if not _cold else 0.70}))
	var dust := Color(0.80, 0.66, 0.48) if not _cold else Color(0.70, 0.67, 0.62)
	drift(7, 110, {"room": Vector3(38, 0.9, 12), "middle": Vector3(1.0, -0.15, -9.0), "large": 1.15, "colour": dust * 0.85, "lit": Color(1.0, 0.84, 0.60) if not _cold else Color(0.90, 0.87, 0.82), "wind": Vector2(1.2 if not _cold else 3.6, 0.1), "dense": 0.22})
	drift(6, 700, {"room": Vector3(24, 2.4, 16), "middle": Vector3(0, 0, -5), "large": 0.007, "colour": dust, "wind": Vector2(2.6 if not _cold else 7.0, 0.3)})
	tell(here, day["air"])
	shot(CROSS, {"look": {"sky": day["sky"], "sun": day["sun"], "sky_light": 0.9, "fill": 0.10, "ssao": 0.3, "shadow_m": 40.0, "blur": 0.10, "glow": 0.4}, "fov": 27.0, "focus": 11.5 if not _cold else 12.0, "deep": 0.35, "sway": 0.7,
		"eye": [[0.0, Vector3(1.4, 0.95, 4.2)], [6.0, Vector3(-0.8, 1.05, 3.8)]], "at": [[0.0, Vector3(1.0, 1.10, -8.0)], [6.0, Vector3(-1.6, 1.10, -8.0)]] if _cold else [[0.0, Vector3(1.0, 0.86, -8.0)], [6.0, Vector3(-1.6, 0.86, -8.0)]],
		"step": func(u: float, d: float) -> void:
			for g in herd:
				g.move(u, d, rise)})


# What is left of the green.
func _water() -> void:
	var here := stage_set()
	facing = float(world["river_at"]) if float(world["river_km"]) < 60.0 else float(world["climb_at"])
	var hour: Array = [[-112.0, 30.0], [-58.0, 12.0]][_one_of(2, 12)]
	var day := LifeCasting.air(world, hour[0], hour[1], 0.0, {"sky": {"cover": 0.30, "high_cover": 0.35}, "air": {"mist": 0.004, "mist_high": 2.0, "haze_km": 12.0}})
	var rise := func(x: float, z: float) -> float:
		var r := Vector2((x - 1.2) * 0.60, z + 7.4).length() + 0.8 * noise(x * 0.14, z * 0.14)
		return -0.42 * (1.0 - smoothstep(2.6, 5.4, r)) + 0.12 * noise(x * 0.12, z * 0.12) * smoothstep(5.0, 8.0, r) + 0.03 * noise(x * 0.7, z * 0.7) + 0.9 * smoothstep(9.0, 30.0, r)
	var level := -0.13
	sheet(rise, ground_mat(TURF if not _cold else [0, Color(0.36, 0.37, 0.18)], [6, Color(0.40, 0.32, 0.23)], {"mixed": 0.44, "tile_m": 1.8, "patch_m": 2.4, "wet_below": level + 0.05, "cracked": 0.0}), 130.0, 200, Vector2(0, -12), 1.8)
	var lie := height_map(rise, 40.0, 512, Vector2(0, -8.0))
	lie.merge({"level": level, "wash_high": 0.0})
	sheet(func(_x, _z): return 0.0, mat("life_water", {"shallow": Color(0.30, 0.25, 0.16), "deep_water": Color(0.085, 0.095, 0.070), "clear_m": 0.30, "wave_m": 0.45, "chop": 0.10, "foam": 0.0, "bank": 0.17, "bank_colour": LifeScene.greens(world) * Color(0.62, 0.50, 0.42)}), 40.0, 30, Vector2(0, -8))
	tell(here, lie)
	far_land(day["air"], {"near": 46.0, "parch": 0.70, "steepest": 12.0})
	var off := func(x: float, z: float) -> float: return Vector2((x - 1.2) * 0.60, z + 7.4).length()
	var leaf := leaf_mat({"dried": 0.10})
	trees(scatter(30, 15.0, 34.0, 0.95, 0.0, func(x, z): return float(off.call(x, z)) > 6.8), leaf, rise, "LOD0", 0.95)
	trees(scatter(26, 36.0, 74.0, 0.8, 0.0), leaf_mat({"dried": 0.8, "bare": 0.35}), rise, "LOD0", 0.85, true, true)
	grass(560, rise, {"dried": 0.35 if not _cold else 0.6, "wind": 0.9}, 24.0, 0.62, -0.02, func(x, z): return float(off.call(x, z)) > 5.4 + 0.8 * _rng.randf() and Vector2(x, z - 3.2).length() > 1.6)
	rocks(18, mat("life_rock", {"detail_m": 0.5, "film": 0.3, "film_colour": Color(0.26, 0.28, 0.16), "film_other": Color(0.38, 0.28, 0.13)}), rise, 0.10, 0.6, func(_i): return Vector2(_rng.randf_range(-12, 12), _rng.randf_range(-17, 1.0)))
	var coat := mat("life_coat", {"gaunt": 0.35})
	var wool := mat("life_coat", {"tint": Color(1.05, 1.0, 0.96)})
	var herd: Array[LifeGrazer] = []
	# They stand where the water is, heads down to it.
	for h in [[-3.0, -4.1, 6.4, 1.0, 0.0, true], [-4.6, -5.6, 7.0, 0.94, 1.7, false], [-2.2, -2.9, 6.6, 0.62, 0.9, false], [-5.4, -8.6, 9.0, 0.98, 2.9, false], [-3.4, -11.2, 9.0, 1.02, 4.1, true], [1.0, -12.9, 11.0, 0.95, 5.0, false], [5.2, -13.0, 9.0, 0.96, 0.6, false], [7.4, -12.2, 9.0, 1.0, 3.5, true]]:
		herd.append(beast("grazers", coat, {"x": h[0], "z": h[1], "way": h[2], "size": h[3], "phase": h[4], "horned": h[5], "young": h[3] < 0.8}))
	if _cold:
		for h in [[-7.2, -7.0, 8.0, 1.72, 0.4], [3.4, -14.6, 9.0, 1.65, 2.2], [-6.4, -4.9, 8.0, 0.95, 3.2]]:
			herd.append(beast("shaggy", wool, {"x": h[0], "z": h[1], "way": h[2], "size": h[3], "phase": h[4], "young": h[3] < 1.2}))
	drift(4, 70, {"room": Vector3(10, 1.6, 8), "middle": Vector3(0, 0.2, -4.5), "large": 0.006, "colour": Color(1.0, 0.94, 0.78)})
	drift(7, 18, {"room": Vector3(30, 0.6, 16), "middle": Vector3(1.0, -0.2, -9), "large": 2.2, "colour": day["air"]["haze"], "lit": Color(0.92, 0.90, 0.84), "wind": Vector2(0.2, 0.05), "dense": 0.07})
	tell(here, day["air"])
	shot(LAST, {"look": {"sky": day["sky"], "sun": day["sun"], "sky_light": 1.35, "fill": 0.12, "ssao": 0.35, "shadow_m": 55.0, "blur": 0.07, "glow": 0.35}, "fov": 35.0, "focus": 7.0, "deep": 0.75, "sway": 0.6, "still": 14.0, "again": 6.0,
		"eye": [[0.0, Vector3(3.4, 0.62, 2.2)], [6.0, Vector3(2.0, 0.85, 1.7)], [40.0, Vector3(-0.8, 1.15, 2.4)]], "at": [[0.0, Vector3(-1.0, 0.85, -6.0)], [6.0, Vector3(-1.0, 0.80, -6.5)], [40.0, Vector3(-0.6, 0.72, -7.5)]],
		"step": func(u: float, d: float) -> void:
			for g in herd:
				g.move(u + 4.0 if not calm else maxf(u, 18.0), d, rise)})
