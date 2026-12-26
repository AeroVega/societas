# Oxygen: what takes light lies over the flats of the tide as far as one sees, under a sky that has never
# been blue. Then its breath, pearl by pearl; the iron of the sea, rusting and sinking; and at last the sky
# itself, changing. The shot of single cells belongs to first life: here it is about what they did together.
extends LifeScene

const FLATS := {
	"coast": {"breath": Color(0.33, 0.36, 0.10), "a": MUD, "b": SAND, "film": Color(0.13, 0.19, 0.075), "other": Color(0.27, 0.13, 0.07), "rock": Color(0.9, 0.85, 0.78), "stones": 5},
	"cays": {"breath": Color(0.13, 0.42, 0.36), "a": SAND, "b": GRAVEL, "film": Color(0.16, 0.23, 0.10), "other": Color(0.38, 0.24, 0.11), "rock": Color(1.0, 0.94, 0.84), "stones": 0},
	"ashen": {"breath": Color(0.46, 0.30, 0.07), "a": [3, Color(0.13, 0.12, 0.12)], "b": [5, Color(0.36, 0.17, 0.07)], "film": Color(0.17, 0.16, 0.055), "other": Color(0.44, 0.17, 0.045), "rock": Color(0.36, 0.32, 0.31), "stones": 26, "hours": [0, 1]},
}
const LIGHT := [[34.0, 15.0, 9.0], [97.0, 27.0, 9.0], [-22.0, 5.5, 8.0]]      # [bearing, height, how much higher once the air is clear]
const UNDER := 4.8            # when the film goes under
const RUST := 9.8
const SKY := 14.4
const PLUME := Color(0.70, 0.58, 0.45)


func build() -> void:
	opens = LifeStage.CALM if calm else LifeStage.SMOKE
	closes = LifeStage.SMOKE
	hear = [0.05, 0.0, 0.26, 0.0]
	matter = {LifeStage.SMOKE: [Color(0.93, 0.80, 0.60), Color(0.62, 0.44, 0.28)]}
	var make: String = part["make"] if FLATS.has(part["make"]) else "coast"
	var of: Dictionary = FLATS[make]
	facing = float(world["coast_at"]) if float(world["coast_km"]) < 60.0 else float(world["land_at"]) + PI
	# The hour: the sun over the flats, beside them, or just up at their far end (not where it would hide the steam).
	var hours: Array = of.get("hours", [0, 1, 2])
	var hour: Array = LIGHT[hours[_one_of(hours.size(), 12)]]
	var before := LifeCasting.air(world, hour[0], hour[1], 1.0, {"air": {"mist": 0.004, "mist_high": 2.5}})
	var after := LifeCasting.air(world, hour[0], hour[1] + hour[2], 0.0)
	var sea_before := LifeCasting.sea(world, 1.0)
	var sea_after := LifeCasting.sea(world, 0.0)
	_flats(of, make, before, after, sea_before, sea_after)
	_breath(of, sea_before, before)
	_rust(sea_before, sea_after)
	words = [[0.8, UNDER, "They cover the shallows, and live on light alone"], [UNDER, RUST, "What they breathe out is oxygen"],
		[RUST, SKY, "The iron in the sea rusts, and sinks to the bottom"], [SKY, INF, "What the sea cannot hold goes into the air"]]


func _flats(of: Dictionary, make: String, before: Dictionary, after: Dictionary, sea_before: Dictionary, sea_after: Dictionary) -> void:
	var flats := stage_set()
	# Low swells of mat with water standing between them, in long bands that follow the shore; far out, more
	# water than mat, and banks of clean sand that stand clear of it.
	var out_at_sea := make == "cays"
	var bar := func(x: float, z: float) -> float:
		var n := noise(x * 0.034 + 21.0, z * 0.062 - 4.0) + 0.16 * noise(x * 0.13, z * 0.2)
		return -0.30 + 0.98 * smoothstep(0.02, 0.62, n) * smoothstep(9.0, 20.0, -z) * (1.0 - smoothstep(75.0, 95.0, -z)) + 0.02 * noise(x * 0.8, z * 0.8)
	var rise := func(x: float, z: float) -> float:
		var y := 0.050 * sin(z * 0.42 + 2.2 * noise(x * 0.05, z * 0.05) + x * 0.06) + 0.075 * noise(x * 0.13, z * 0.17) + 0.012 * noise(x * 1.1, z * 1.1)
		if out_at_sea:
			y = 1.5 * y - 0.030
		return y - 0.012 - 0.35 * smoothstep(70.0, 150.0, -z)
	# (What the water knows of its floor ends 60 m off: before it does, the floor sinks out of sight.)
	const FLOOR := -1.1
	var lie := height_map(func(x: float, z: float) -> float:
		var y: float = maxf(rise.call(x, z), bar.call(x, z)) if out_at_sea else rise.call(x, z)
		return lerpf(y, FLOOR, maxf(smoothstep(60.0, 97.0, -z), smoothstep(36.0, 58.0, absf(x)))), 120.0, 768, Vector2(0, -40.0))
	lie["ground_over"].w = FLOOR
	lie.merge({"level": -0.022, "wash_high": 0.0})
	var mats := ground_mat(of["a"], of["b"], {"mixed": 0.46, "film": 0.80, "film_colour": of["film"], "film_other": of["other"], "tile_m": 1.6, "patch_m": 3.2, "wet_below": -0.005, "cracked": 0.55, "crack_m": 0.62, "mats": 1.0})
	sheet(rise, mats, 240.0, 300, Vector2(0, -30.0), 2.0)
	if out_at_sea:
		sheet(bar, ground_mat([3, Color(0.86, 0.80, 0.68)], LifeCasting.sand(world), {"mixed": 0.4, "ripples": 0.8, "tile_m": 1.4, "patch_m": 2.6, "wet_below": 0.02}), 200.0, 260, Vector2(0, -40.0), 1.4)
	var water := mat("life_water", {"clear_m": 0.20 if not out_at_sea else 0.42, "wave_m": 0.9, "chop": 0.22 if not out_at_sea else 0.34, "foam": 0.0})
	sheet(func(_x, _z): return 0.0, water, 6000.0, 60, Vector2(0, 0), 4.0)
	far_land(before["air"], {"life": 0.0, "near": 120.0, "base": 0.0, "steepest": 7.0, "sea_ahead": 2500.0})
	var rock := mat("life_rock", {"film": 0.45, "film_colour": of["film"], "film_other": of["other"], "tint": of["rock"], "detail_m": 0.5})
	for i in int(of["stones"]):
		var p: Vector2 = scatter(1, 6.0, 46.0, 0.9)[0]
		if absf(p.x) < 1.4:
			continue
		var big := _rng.randf_range(0.25, 1.1)
		stand(LifeStage.model("pioneers", ["Rock_A", "Rock_B", "Rock_C"][i % 3]), rock, spot(p.x, p.y, float(rise.call(p.x, p.y)) - 0.35 * big, big, 0.25))
	if make == "coast" and _one_of(2, 13) == 1:
		# On some coasts they have built where the camera goes by as well: heads that stand out of the water.
		for i in 40:
			var p := Vector2(_rng.randf_range(-9.0, 10.0), _rng.randf_range(-15.0, -1.2))
			if absf(p.x - 0.2) < 1.1 and p.y > -5.0:
				continue
			var big := _rng.randf_range(0.45, 1.05)
			stand(LifeStage.model("microbes", ["Mound_B", "Mound_C", "Mound_A"][i % 3]), rock, Transform3D(Basis(Vector3.UP, _rng.randf() * TAU).scaled(Vector3(big * 1.2, big * 0.62, big * 1.2)), Vector3(p.x, float(rise.call(p.x, p.y)) - 0.10 * big, p.y)))
	if not out_at_sea:
		# Low domes in rows, on the far side: some of the mats have begun to build.
		for i in 34:
			var x := _rng.randf_range(-26.0, 26.0)
			var z := -16.0 - 4.0 * (i % 5) + _rng.randf_range(-1.2, 1.2)
			var big := _rng.randf_range(0.5, 1.1)
			stand(LifeStage.model("microbes", "Mound_B"), rock, spot(x, z, float(rise.call(x, z)) - 0.42 * big, big, 0.08))
	var plumes := []
	if make == "ashen" and float(world["volcano_km"]) <= 330.0:
		# What the mountain breathes, from cracks in the flat.
		for i in 5:
			var p := Vector2([-7.0, 6.0, -15.0, 13.0, 2.5][i], [-14.0, -20.0, -30.0, -34.0, -45.0][i])
			plumes.append(drift(3, 60, {"room": Vector3(6.0, 15.0, 6.0), "middle": Vector3(p.x, 0.0, p.y), "large": 1.15, "colour": PLUME}))
	var steam := drift(7, 34, {"room": Vector3(90, 1.5, 60), "middle": Vector3(0, 0.1, -38), "large": 7.0, "colour": before["air"]["haze"], "lit": before["air"]["haze_sun"], "wind": Vector2(0.7, 0.1), "dense": 0.16})
	var old := {"shallow": (sea_before["water"] as Color).lerp(Color(0.40, 0.33, 0.16), 0.55), "deep_water": Color(0.10, 0.17, 0.085)}
	if out_at_sea:
		old = {"shallow": Color(0.27, 0.40, 0.19), "deep_water": Color(0.045, 0.19, 0.115)}      # iron, and no mud to hide its green
	var new := {"shallow": (sea_after["water"] as Color).lerp(Color(0.45, 0.62, 0.55), 0.35), "deep_water": (sea_after["water"] as Color).darkened(0.30)}
	tell(flats, before["air"])
	tell(flats, lie)
	tell(flats, old)
	var look := {"sky": before["sky"], "sun": before["sun"], "sky_light": 1.0, "fill": 0.08, "shadow_m": 30.0, "ssao": 0.15, "glow": 0.35, "blur": 0.08}
	shot(0.0, {"look": look, "fov": 50.0, "focus": 4.5, "deep": 0.8, "sway": 0.5,
		"eye": [[0.0, Vector3(-2.4, 2.60, 6.0)], [5.4, Vector3(0.2, 0.95, -0.6)]], "at": [[0.0, Vector3(0.2, -0.6, -4.0)], [5.4, Vector3(2.0, 0.15, -10.0)]]})
	# The same flats at the end, from higher and higher, while the air over them changes.
	var last := look.duplicate()
	last["shadow_m"] = 70.0
	var clear := {"sky": after["sky"], "sun": after["sun"], "sky_light": 1.0, "fill": 0.08, "shadow_m": 70.0, "ssao": 0.15, "glow": 0.25, "blur": 0.08}
	(clear["sky"] as Dictionary)["race"] = 0.055
	(last["sky"] as Dictionary)["race"] = 0.0
	var first_film: Color = of["film"]
	shot(SKY, {"set": flats, "look": last, "fov": [[0.0, 48.0], [6.0, 56.0]], "sway": 0.4, "still": 5.0,
		"eye": [[0.0, Vector3(1.2, 1.5, 3.0)], [6.0, Vector3(-1.0, 9.5, 9.0)], [30.0, Vector3(-3.0, 11.0, 6.0)]], "at": [[0.0, Vector3(3.0, 1.6, -14.0)], [6.0, Vector3(2.0, 2.0, -30.0)]],
		"step": func(u: float, _d: float) -> void:
			var turned := smoothstep(0.3, 4.4, u)
			if u < 5.0 or calm:
				relight(between(last, clear, turned))
				tell(flats, between(before["air"], after["air"], turned))
				tell(flats, between(old, new, turned))
				steam.set_shader_parameter("dense", 0.16 * (1.0 - turned))
				for plume: ShaderMaterial in plumes:
					plume.set_shader_parameter("colour", PLUME.lerp(Color(0.80, 0.84, 0.90), turned))
				mats.set_shader_parameter("film_colour", first_film.lerp(Color(0.13, 0.25, 0.06), turned * 0.7))})


# Threads that stand up into the light, and the gas that gathers on them.
func _breath(of: Dictionary, sea_before: Dictionary, before: Dictionary) -> void:
	var here := stage_set()
	var knolls := func(x: float, z: float) -> float: return 0.34 * noise(x * 0.42 + 9.0, z * 0.42) + 0.05 * noise(x * 2.4, z * 2.4)
	var film: Color = of["film"]
	sheet(knolls, ground_mat(MUD, GRAVEL, {"mixed": 0.35, "film": 0.92, "film_colour": film * 0.9, "tile_m": 2.2, "patch_m": 1.0}), 24.0, 110, Vector2(0, -5), 1.3)
	var green := mat("life_plant", {"size": 1.6, "wind": 1.6, "tint": Color(0.62, 0.62, 0.62)})
	var kinds := [tuft(9, 1.7, 0.016, Color(0.20, 0.30, 0.10), Color(0.66, 0.84, 0.28)), tuft(7, 2.4, 0.020, Color(0.16, 0.28, 0.14), Color(0.52, 0.82, 0.38)), tuft(12, 0.8, 0.020, Color(0.36, 0.20, 0.09), Color(0.84, 0.56, 0.22))]
	var spots := [[], [], []]
	var gas := []
	for i in 760:
		var z := _rng.randf_range(-11.0, 1.6)
		var x := _rng.randf_range(-0.72, 0.72) * (4.0 - z)
		var kind := 0 if i % 5 < 2 else (1 if i % 5 < 3 else 2)
		if noise(x * 0.5, z * 0.5) < -0.10 or Vector2(x - 0.15, z - 1.2).length() < [1.95, 2.60, 1.75][kind]:
			continue      # (none so near that it would lie across the lens)
		var y: float = knolls.call(x, z)
		var size := _rng.randf_range(0.55, 1.15)
		spots[kind].append([spot(x, z, y - 0.02, size, 0.15), _rng.randf()])
		for k in 5 if z > -6.0 else 2:
			gas.append(Vector3(x, y, z) + Vector3(_rng.randf_range(-0.45, 0.45), _rng.randf_range(0.05, 0.85) * [1.3, 1.8, 0.5][kind], _rng.randf_range(-0.45, 0.45)) * size)
	for k in 3:
		strew(kinds[k], green, spots[k], false)
	pearls(gas, {"large": 0.085, "room": Vector3(1.0, 5.0, 1.0), "colour": Color(0.98, 1.0, 0.94)})
	drift(1, 200, {"room": Vector3(9, 4.5, 9), "middle": Vector3(0, 0, -3), "large": 0.018, "colour": Color(1.0, 0.95, 0.75)})
	var round_1 := sea_round()
	tell(here, {"sea": 4.6, "water": (sea_before["water"] as Color).lerp(of["breath"], 0.45), "murk": 0.115, "beams": 1.35, "fade": 0.4, "toward_sun": LifeCasting.way(-14.0, 48.0)})
	round_1.material_override.set_shader_parameter("sky", Color(1.0, 0.90, 0.66))
	shot(UNDER, {"sea": true, "look": {"sun": [LifeCasting.way(-14.0, 48.0), Color(1.0, 0.90, 0.66), 1.7], "ambient": [Color(0.52, 0.60, 0.36), 0.85], "glow": 0.5, "shadow_m": 14.0, "blur": 0.13}, "fov": 44.0,
		"focus": [[0.0, 1.7], [2.4, 2.4], [5.2, 4.5]], "deep": 0.34, "sway": 0.6,
		"eye": [[0.0, Vector3(0.45, 0.62, 2.2)], [5.2, Vector3(-0.10, 1.05, 0.55)]], "at": [[0.0, Vector3(0.0, 1.00, -0.6)], [2.6, Vector3(-0.1, 1.7, -2.4)], [5.2, Vector3(-0.3, 4.2, -4.0)]],
		"step": func(_u: float, _d: float) -> void: round_1.position = _eye})


# Red snow: the sea gives up its iron, and is blue for the first time.
func _rust(sea_before: Dictionary, sea_after: Dictionary) -> void:
	var here := stage_set()
	var deep := 9.0
	var bed := func(x: float, z: float) -> float: return 0.6 * noise(x * 0.07, z * 0.07) + 0.12 * noise(x * 0.4, z * 0.4) - 0.9 * smoothstep(-14.0, -40.0, z)
	sheet(bed, ground_mat([3, Color(0.42, 0.155, 0.075)], [2, Color(0.24, 0.085, 0.055)], {"mixed": 0.5, "ripples": 1.0, "tile_m": 1.8, "patch_m": 1.8}), 90.0, 120, Vector2(0, -12), 1.6)
	var rock := mat("life_rock", {"film": 0.5, "film_colour": Color(0.46, 0.17, 0.07), "film_other": Color(0.34, 0.11, 0.06), "tint": Color(0.70, 0.46, 0.38), "detail_m": 0.6})
	for r in [[-2.6, -3.6, 1.1, "Rock_A"], [3.6, -6.5, 1.8, "Rock_B"], [-7.0, -10.0, 2.4, "Rock_C"], [1.9, -1.2, 0.45, "Rock_C"], [8.0, -14.0, 3.0, "Rock_A"], [-1.0, -12.0, 1.4, "Rock_B"]]:
		stand(LifeStage.model("pioneers", r[3]), rock, spot(r[0], r[1], float(bed.call(r[0], r[1])) - 0.3 * r[2], r[2], 0.2))
	var flakes := drift(2, 9000, {"room": Vector3(15, deep, 15), "middle": Vector3(0.6, 0, -4.5), "large": 0.0175, "colour": Color(0.86, 0.33, 0.13), "share": 1.0})
	var round_1 := sea_round()
	var from: Color = (sea_before["water"] as Color).lerp(Color(0.33, 0.31, 0.12), 0.72)
	var to: Color = (sea_after["water"] as Color).lerp(Color(0.02, 0.34, 0.56), 0.35)
	tell(here, {"sea": deep, "fade": 0.40, "toward_sun": LifeCasting.way(20.0, 60.0)})
	shot(RUST, {"sea": true, "look": {"sun": [LifeCasting.way(20.0, 60.0), Color(1.0, 0.95, 0.80), 3.2], "ambient": [Color(0.55, 0.66, 0.60), 1.05], "glow": 0.45, "shadow_m": 24.0, "far": 160.0, "blur": 0.07}, "fov": 58.0, "sway": 0.5, "focus": 6.0, "deep": 0.8,
		"eye": [[0.0, Vector3(-0.8, 1.1, 2.4)], [5.0, Vector3(0.8, 3.0, -0.4)]], "at": [[0.0, Vector3(0.6, 1.3, -4.0)], [2.4, Vector3(0.8, 2.6, -5.5)], [5.0, Vector3(1.6, 8.6, -7.4)]],
		"step": func(u: float, _d: float) -> void:
			var clear := smoothstep(0.7, 4.3, u)
			tell(here, {"water": from.lerp(to, clear), "murk": lerpf(0.135, 0.050, clear), "beams": lerpf(0.75, 1.35, clear)})
			flakes.set_shader_parameter("share", lerpf(1.0, 0.16, clear))
			round_1.position = _eye})
