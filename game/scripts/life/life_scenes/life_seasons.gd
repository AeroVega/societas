# A sky that wanders: where the planet leans far over, or comes to lean, one place is given a year of
# extremes. A year goes by before a camera that does not move; those who live there move instead, after the
# light; and where the seasons stay within reach they stay too, with their young.
extends LifeScene

const FOLLOW := 10.2
const STAY := 15.8
const YEAR := 9.6


func build() -> void:
	opens = LifeStage.LEAVES
	closes = LifeStage.LEAVES
	hear = [0.12, 0.0, 0.0, 0.0]
	turns = [{"at": STAY, "kind": LifeStage.LEAVES}]
	matter = {LifeStage.LEAVES: [Color(0.40, 0.26, 0.09), Color(0.055, 0.035, 0.018)]}
	_year()
	_follow()
	_stay()
	words = [[0.8, FOLLOW, "The sky wanders: one place is given every climate in a year"], [FOLLOW, STAY, "What lives there follows the light"],
		[STAY, INF, "Here the seasons stay within reach, and what can walk has come"]]


func _year() -> void:
	var here := stage_set()
	facing = float(world["climb_at"])
	var rise := func(x: float, z: float) -> float:
		return 0.5 * noise(x * 0.045, z * 0.045) + 0.06 * noise(x * 0.5, z * 0.5) + 0.0002 * z * z * smoothstep(0.0, -40.0, z) + 0.7 * exp(-Vector2(x - 3.8, z + 23.0).length_squared() / 70.0)
	var ground := ground_mat(TURF, [1, Color(0.50, 0.43, 0.24)], {"mixed": 0.4, "tile_m": 1.9, "patch_m": 3.4})
	sheet(rise, ground, 150.0, 170, Vector2(0, -20), 1.6)
	var land := far_land({}, {"near": 62.0, "steepest": 12.0}).material_override as ShaderMaterial
	var leaf := leaf_mat({"turned": Color(0.78, 0.36, 0.07)})
	trees([Vector2(3.8, -23.0)], leaf, rise, "LOD0", 1.12, true, true)
	trees([Vector2(-10.0, -31.0), Vector2(-15.0, -36.0), Vector2(15.0, -40.0), Vector2(20.0, -35.0), Vector2(-26.0, -46.0), Vector2(10.0, -54.0), Vector2(-7.0, -58.0), Vector2(31.0, -52.0)], leaf, rise, "LOD0", 1.0, true, true)
	var blades := grass(780, rise, {"wind": 1.1}, 40.0, 0.62, -0.06, func(x, z): return Vector2(x, z - 4.0).length() > 1.6)
	var rock := mat("life_rock", {"detail_m": 0.5, "film": 0.3, "film_colour": Color(0.26, 0.28, 0.16), "film_other": Color(0.38, 0.28, 0.13)})
	rocks(12, rock, rise, 0.2, 0.9, func(i): return Vector2(_rng.randf_range(-14, 14), _rng.randf_range(-24, -3.0)) if i > 1 else Vector2([-3.1, -2.2][i], [-3.4, -2.6][i]))
	var flakes := drift(6, 1500, {"room": Vector3(22, 7.0, 20), "middle": Vector3(0, 0, -6), "large": 0.013, "colour": Color(1.0, 1.0, 1.0), "wind": Vector2(1.0, 0.4)})
	var fallen := drift(6, 240, {"room": Vector3(20, 5.0, 16), "middle": Vector3(0, 0, -7), "large": 0.030, "colour": Color(0.80, 0.42, 0.10), "wind": Vector2(1.5, 0.3)})
	var base := LifeCasting.air(world, -20.0, 20.0)
	tell(here, base["air"])
	var look := {"sky": base["sky"], "sun": base["sun"], "sky_light": 1.0, "fill": 0.08, "ssao": 0.4, "shadow_m": 70.0, "glow": 0.3}
	var pose := func(u: float) -> void:
		# From midwinter round to the edge of the next.
		var y := clampf(u / YEAR, 0.0, 1.0)
		var warm := 0.5 - 0.5 * cos(y * TAU)
		var snow := maxf(1.0 - smoothstep(0.10, 0.27, y), smoothstep(0.88, 0.99, y))
		var green := smoothstep(0.20, 0.36, y)
		var parched := smoothstep(0.46, 0.60, y) * (1.0 - 0.5 * smoothstep(0.66, 0.78, y))
		var turned := smoothstep(0.64, 0.80, y)
		var bare := maxf(1.0 - green, smoothstep(0.78, 0.93, y))
		ground.set_shader_parameter("snow", 0.92 * snow)
		ground.set_shader_parameter("mixed", 0.38 + 0.30 * parched + 0.12 * (1.0 - green))
		land.set_shader_parameter("whiten", 0.90 * snow)
		land.set_shader_parameter("parch", clampf(0.85 * parched + 0.4 * turned + 0.4 * (1.0 - green), 0.0, 1.0))
		leaf.set_shader_parameter("snow", 0.8 * snow)
		leaf.set_shader_parameter("bare", bare)
		leaf.set_shader_parameter("autumn", turned)
		leaf.set_shader_parameter("dried", 0.35 * parched)
		blades.set_shader_parameter("grown", lerpf(0.55, 1.0, green))
		blades.set_shader_parameter("dried", clampf(1.0 - green + parched + turned, 0.0, 1.0))
		blades.set_shader_parameter("snow", 0.7 * snow)
		rock.set_shader_parameter("snow", 0.75 * snow)
		flakes.set_shader_parameter("share", snow)
		fallen.set_shader_parameter("share", smoothstep(0.70, 0.80, y) * (1.0 - smoothstep(0.90, 0.97, y)))
		# The sun: along the horizon in the dark half, over the head in the bright one.
		var high := lerpf(5.0, 66.0, pow(warm, 1.25))
		var now := LifeCasting.air(world, lerpf(96.0, 264.0, y), high, 0.0, {"sky": {"cover": lerpf(0.42, 0.16, warm)}, "air": {"mist": 0.004 * snow}})
		tell(here, now["air"])
		var later := {"sky": now["sky"], "sun": now["sun"]}
		later["sky"]["race"] = 0.55 * y
		later.merge(look)
		relight(later)
	shot(0.0, {"look": look, "fov": 40.0, "sway": 0.0, "still": 3.6, "eye": [[0.0, Vector3(-0.6, 1.55, 4.2)], [YEAR, Vector3(-0.2, 1.55, 3.8)]], "at": [[0.0, Vector3(1.0, 3.9, -13.0)]],
		"step": func(u: float, _d: float) -> void: pose.call(u)})


func _follow() -> void:
	var here := stage_set()
	facing = float(world["land_at"]) + PI * 0.5
	var day := LifeCasting.air(world, -14.0, 5.5, 0.0, {"sky": {"cover": 0.26, "high_cover": 0.5}, "air": {"mist": 0.007, "mist_high": 2.2, "haze_km": 15.0}})
	var rise := func(x: float, z: float) -> float:
		return 0.7 * noise(x * 0.03, z * 0.035) + 0.05 * noise(x * 0.5, z * 0.5)
	sheet(rise, ground_mat([0, Color(0.34, 0.35, 0.16)], STRAW, {"mixed": 0.5, "tile_m": 2.0, "patch_m": 3.5}), 190.0, 160, Vector2(0, -26), 1.6)
	far_land(day["air"], {"near": 80.0, "steepest": 9.0, "parch": 0.3})
	grass(900, rise, {"dried": 0.55, "wind": 1.5}, 46.0, 0.6, -0.08, func(x, z): return Vector2(x, z - 4.0).length() > 1.4)
	var coat := mat("life_coat", {"winter": 0.2})
	var herd: Array[LifeGrazer] = []
	for i in 22:
		var young := i % 6 == 4
		herd.append(beast("grazers", coat, {"x": -14.0, "z": -7.5 - 1.7 * (i % 5) - 0.42 * i, "way": 9.0 + 1.55 * i, "size": 0.62 if young else _rng.randf_range(0.92, 1.05), "phase": i * 1.13, "young": young, "horned": i % 3 == 0, "going": 0.92 + 0.08 * sin(i * 2.1)}))
	drift(7, 60, {"room": Vector3(50, 0.8, 20), "middle": Vector3(0, -0.1, -14), "large": 1.7, "colour": day["air"]["haze"], "lit": Color(1.0, 0.80, 0.56), "wind": Vector2(-0.8, 0.0), "dense": 0.16})
	tell(here, day["air"])
	shot(FOLLOW, {"look": {"sky": day["sky"], "sun": day["sun"], "sky_light": 1.05, "fill": 0.12, "ssao": 0.3, "shadow_m": 60.0, "blur": 0.09, "glow": 0.5}, "fov": 30.0, "focus": 12.0, "deep": 0.6, "sway": 0.8,
		"eye": [[0.0, Vector3(3.0, 0.72, 4.0)], [6.6, Vector3(0.0, 1.35, 4.0)]], "at": [[0.0, Vector3(1.8, 1.25, -9.0)], [6.6, Vector3(-2.2, 1.25, -9.0)]],
		"step": func(u: float, d: float) -> void:
			for g in herd:
				g.move(u, d, rise)})


func _stay() -> void:
	var here := stage_set()
	facing = float(world["climb_at"])
	var hour: Array = [[104.0, 26.0], [56.0, 12.0]][_one_of(2, 12)]
	var day := LifeCasting.air(world, hour[0], hour[1], 0.0, {"air": {"mist": 0.003, "mist_high": 2.0, "haze_km": 16.0}})
	var rise := func(x: float, z: float) -> float:
		return 0.35 * noise(x * 0.09, z * 0.09) + 0.05 * noise(x * 0.6, z * 0.6) + 0.0016 * z * z * smoothstep(-8.0, -30.0, z)
	sheet(rise, ground_mat(TURF, SOIL, {"mixed": 0.40, "tile_m": 1.8, "patch_m": 2.4}), 140.0, 170, Vector2(0, -14), 1.7)
	far_land(day["air"], {"near": 56.0, "steepest": 12.0})
	trees(scatter(44, 20.0, 60.0, 1.0, 0.14, func(x, z): return absf(x + 0.18 * z) > 6.5), leaf_mat(), rise, "LOD0", 1.0)
	var clear := func(x: float, z: float) -> bool: return Vector2(x, z - 3.0).length() > 1.5
	grass(760, rise, {"dried": 0.15, "wind": 1.0}, 26.0, 0.62, -0.06, clear)
	# The flowers of a short spring.
	var spots := []
	for p: Vector2 in scatter(170, 2.4, 15.0, 0.9, 0.2):
		spots.append([spot(p.x, p.y + 3.0, float(rise.call(p.x, p.y + 3.0)), _rng.randf_range(2.2, 3.8)), _rng.randf()])
	strew(LifeStage.model("pioneers", "Stalks_A"), mat("life_plant", {"size": 0.085, "tint": Color.from_hsv(_rng.randf_range(0.10, 0.18), 0.55, 1.3)}), spots, false)
	rocks(9, mat("life_rock", {"detail_m": 0.5, "film": 0.35, "film_colour": Color(0.28, 0.30, 0.17), "film_other": Color(0.38, 0.28, 0.13)}), rise, 0.2, 0.8, func(i): return Vector2(_rng.randf_range(-12, 12), _rng.randf_range(-20, -2.0)))
	var coat := mat("life_coat")
	var herd: Array[LifeGrazer] = []
	for h in [[0.9, -4.0, 6.4, 1.0, 0.0, true], [-0.6, -2.7, 6.0, 0.60, 0.9, false], [-2.9, -5.6, 7.5, 0.93, 1.7, false], [-1.8, -4.4, 7.2, 0.57, 2.4, false], [2.9, -6.6, 8.5, 0.96, 0.6, false], [-0.9, -8.6, 8.5, 0.94, 2.9, false], [-5.8, -8.8, 10.0, 1.02, 4.1, true], [4.6, -9.8, 12.5, 0.95, 5.0, false], [3.9, -5.4, 9.0, 0.61, 5.7, false]]:
		herd.append(beast("grazers", coat, {"x": h[0], "z": h[1], "way": h[2], "size": h[3], "phase": h[4], "horned": h[5], "young": h[3] < 0.8}))
	drift(4, 60, {"room": Vector3(11, 1.8, 10), "middle": Vector3(0, 0.3, -4), "large": 0.006, "colour": Color(1.0, 0.95, 0.80)})
	tell(here, day["air"])
	shot(STAY, {"look": {"sky": day["sky"], "sun": day["sun"], "sky_light": 1.35, "fill": 0.12, "ssao": 0.35, "shadow_m": 60.0, "blur": 0.07, "glow": 0.3}, "fov": 38.0, "focus": 6.5, "deep": 0.7, "sway": 0.6, "still": 14.0, "again": 6.0,
		"eye": [[0.0, Vector3(-1.9, 0.75, 4.2)], [6.0, Vector3(-0.9, 1.10, 3.0)], [40.0, Vector3(0.9, 1.25, 2.6)]], "at": [[0.0, Vector3(0.0, 0.95, -5.0)], [6.0, Vector3(0.1, 0.92, -5.0)], [40.0, Vector3(-0.2, 0.88, -6.0)]],
		"step": func(u: float, d: float) -> void:
			for g in herd:
				g.move(u + 4.0 if not calm else maxf(u, 18.0), d, rise)})
