# The first life, where the sea is shallow and the light comes down to its floor: what something living has
# built there, the film that built it, and at last the builders themselves, dividing. What they build is as
# the sea is (LifeCasting.PLAYS): single mounds on open sand, columns in deeper water, or a reef of low domes
# close under the waves.
extends LifeScene

enum { MOUNDS, COLUMNS, REEF }

const FORMS := {"mounds": MOUNDS, "columns": COLUMNS, "reef": REEF}
const BUILT := {
	MOUNDS: {"deep": 4.2, "sun": [-55.0, 62.0], "light": 2.7, "film": Color(0.24, 0.34, 0.20), "warm": Color(0.34, 0.36, 0.13), "other": Color(0.50, 0.36, 0.15), "rock": Color(1.0, 0.95, 0.85), "says": "Mounds built in the shallows, layer on layer, by what lives on them"},
	COLUMNS: {"deep": 7.6, "sun": [-24.0, 44.0], "light": 2.3, "film": Color(0.40, 0.13, 0.19), "warm": Color(0.46, 0.15, 0.14), "other": Color(0.17, 0.25, 0.15), "rock": Color(0.86, 0.80, 0.78), "says": "Columns as tall as a tree is wide, built layer on layer by what lives on them"},
	REEF: {"deep": 2.7, "sun": [58.0, 66.0], "light": 3.1, "film": Color(0.42, 0.36, 0.13), "warm": Color(0.52, 0.36, 0.11), "other": Color(0.22, 0.34, 0.16), "rock": Color(1.0, 0.92, 0.76), "says": "A reef in the shallows, built layer on layer by what lives on it"},
}


func build() -> void:
	opens = LifeStage.SEA_LINE
	closes = LifeStage.SEA_LINE
	var sea_here := LifeCasting.sea(world, 0.9)
	var form: int = FORMS.get(part["make"], MOUNDS)
	var of: Dictionary = BUILT[form]
	var deep: float = of["deep"]
	var sea_blue: Color = sea_here["water"]
	if form == COLUMNS:
		sea_blue = sea_blue.lerp(Color(0.02, 0.17, 0.25), 0.45)
	elif form == REEF:
		sea_blue = sea_blue.lerp(Color(0.16, 0.52, 0.42), 0.40)
	var water := {"sea": deep, "water": sea_blue, "murk": float(sea_here["murk"]) * [1.0, 1.0, 0.75][form], "beams": float(sea_here["beams"]) * [1.0, 1.45, 0.8][form]}
	var warm := smoothstep(14.0, 27.0, float(world["temp_c"]))
	var film := (of["film"] as Color).lerp(of["warm"], warm)
	var day := {"sun": [LifeCasting.way(of["sun"][0], of["sun"][1]), Color(1.0, 0.97, 0.86), of["light"]], "ambient": [Color(0.42, 0.72, 0.76).lerp(Color(0.26, 0.50, 0.66), 0.7 if form == COLUMNS else 0.0), 1.0], "shadow_m": 16.0, "glow": 0.4}

	# What they have built.
	var reef := stage_set()
	var bed := func(x: float, z: float) -> float:
		return 0.34 * noise(x * 0.16, z * 0.16) + 0.05 * noise(x * 0.9, z * 0.9)
	sheet(bed, ground_mat(LifeCasting.sand(world), GRAVEL, {"mixed": 0.40, "ripples": 1.0, "film": 0.40, "film_colour": film, "tile_m": 1.4}), 60.0, 150, Vector2(0, -4), 1.5)
	var rock := mat("life_rock", {"film": 0.66, "film_colour": film * 1.15, "film_other": of["other"], "tint": of["rock"]})
	match form:
		MOUNDS: _mounds(rock, bed)
		COLUMNS: _columns(rock, bed)
		REEF: _reef(rock, bed)
	var round_1 := sea_round()
	drift(1, 420, {"room": Vector3(16, 4.5, 16), "large": 0.012, "colour": Color(0.75, 0.90, 0.80), "share": 0.9})
	drift(0, 240, {"room": Vector3(9, deep, 11), "middle": Vector3(0, 0.1, -2.5), "large": 0.022, "share": 0.5})
	tell(reef, water)
	var reef_step := func(_u: float, _d: float) -> void: round_1.position = _eye
	var way_in: Array = [
		# Down to the first of them, until it fills the picture.
		{"fov": 52.0, "eye": [[0.0, Vector3(-1.9, 2.7, 8.6)], [2.2, Vector3(-0.75, 1.25, 5.2)], [4.8, Vector3(0.10, 0.98, 1.4)], [7.0, Vector3(0.46, 1.02, -0.30)]],
			"at": [[0.0, Vector3(0.2, 0.3, -1.0)], [2.2, Vector3(0.4, 0.5, -2.0)], [4.8, Vector3(0.62, 0.70, -1.9)], [7.0, Vector3(0.66, 0.72, -1.7)]]},
		# Down among them, and up along them to the light.
		{"fov": 60.0, "eye": [[0.0, Vector3(1.6, 5.4, 9.5)], [2.4, Vector3(0.6, 2.3, 5.4)], [4.8, Vector3(0.0, 0.85, 1.9)], [7.0, Vector3(-0.15, 0.80, 0.2)]],
			"at": [[0.0, Vector3(0.0, 1.2, -2.0)], [2.4, Vector3(0.0, 1.3, -3.0)], [4.8, Vector3(-0.1, 2.0, -4.0)], [7.0, Vector3(-0.2, 3.3, -4.4)]]},
		# Along over it, close under the waves.
		{"fov": 56.0, "eye": [[0.0, Vector3(3.4, 2.2, 7.6)], [2.4, Vector3(2.0, 1.55, 4.2)], [4.8, Vector3(0.7, 1.22, 1.2)], [7.0, Vector3(-0.3, 1.12, -1.2)]],
			"at": [[0.0, Vector3(0.0, 0.1, -2.0)], [2.4, Vector3(-0.8, 0.2, -3.6)], [4.8, Vector3(-1.6, 0.35, -5.6)], [7.0, Vector3(-2.2, 0.40, -7.4)]]}]
	var first: Dictionary = way_in[form]
	first.merge({"sea": true, "look": day, "still": 6.0, "sway": 0.6, "step": reef_step})
	shot(0.0, first)

	# What lives on them, a hand's breadth across: threads that sway together, and the grit they hold.
	# (Twenty times its size.)
	var mat_set := stage_set()
	var knolls := func(x: float, z: float) -> float:
		return 0.42 * noise(x * 0.45 + 40.0, z * 0.45) + 0.12 * noise(x * 1.7, z * 1.7) + 0.03 * noise(x * 6.0, z * 6.0)
	sheet(knolls, ground_mat(MUD, GRAVEL, {"mixed": 0.42, "film": 0.72, "film_colour": film * 0.85, "tile_m": 2.6, "patch_m": 0.9}), 22.0, 130, Vector2(0, -5), 1.4)
	var green := tuft(16, 0.42, 0.010, film.darkened(0.45), film.lightened(0.25))
	var gold := tuft(12, 0.30, 0.012, Color(0.40, 0.27, 0.10), Color(0.78, 0.62, 0.24))
	var spots := [[], []]
	for i in 2600:
		var z := _rng.randf_range(-11.0, 2.2)
		var x := _rng.randf_range(-0.75, 0.75) * (4.0 - z)
		var thick := noise(x * 0.8, z * 0.8)
		if thick < -0.10:
			continue
		var up := Vector3(-(float(knolls.call(x + 0.1, z)) - float(knolls.call(x - 0.1, z))) * 5.0, 1.0, -(float(knolls.call(x, z + 0.1)) - float(knolls.call(x, z - 0.1))) * 5.0).normalized()
		var side := up.cross(Vector3(0.3, 0.2, 0.9)).normalized().rotated(up, _rng.randf() * TAU)
		spots[1 if noise(x * 0.5 + 9.0, z * 0.5) > 0.16 else 0].append([Transform3D(Basis(side, up, side.cross(up)).scaled(Vector3.ONE * _rng.randf_range(0.6, 1.5) * (0.7 + thick)), Vector3(x, float(knolls.call(x, z)) - 0.02, z)), _rng.randf()])
	var threads := mat("life_plant", {"size": 0.9, "wind": 2.6})
	strew(green, threads, spots[0], false)
	strew(gold, threads, spots[1], false)
	var round_2 := sea_round()
	drift(0, 160, {"room": Vector3(7, 3.4, 8), "middle": Vector3(0, 0.1, -3.0), "large": 0.045, "share": 0.8})
	drift(1, 260, {"room": Vector3(9, 3.5, 9), "middle": Vector3(0, 0, -3), "large": 0.02, "colour": Color(0.9, 0.95, 0.8), "share": 0.9})
	tell(mat_set, water)
	tell(mat_set, {"murk": 0.13, "sea": 3.2})
	var near := day.duplicate()
	near["shadow_m"] = 12.0
	near["blur"] = 0.16
	shot(6.4, {"sea": true, "look": near, "fov": 34.0, "focus": 2.6, "deep": 0.25, "sway": 0.8,
		"eye": [[0.0, Vector3(1.1, 1.50, 3.6)], [5.2, Vector3(0.15, 0.95, 1.7)]], "at": [[0.0, Vector3(0.1, 0.30, -1.2)], [5.2, Vector3(-0.1, 0.36, -1.0)]],
		"step": func(_u: float, _d: float) -> void: round_2.position = _eye})

	# The builders.
	stage_set()
	var tones := [
		[Color(0.55, 0.92, 0.62).lerp(Color(0.80, 0.92, 0.42), warm * 0.6), Color(0.03, 0.24, 0.13), Color(0.95, 1.0, 0.66)],
		[Color(0.46, 0.84, 0.92), Color(0.02, 0.17, 0.26), Color(0.85, 0.97, 1.0)],
		[Color(0.95, 0.72, 0.44), Color(0.26, 0.12, 0.04), Color(1.0, 0.90, 0.70)]]
	if form == COLUMNS:
		tones[0] = [Color(0.94, 0.52, 0.66), Color(0.24, 0.03, 0.12), Color(1.0, 0.84, 0.80)]      # those that live on a redder light
	elif form == REEF:
		tones = [tones[2], tones[0], tones[1]]
	var micro := LifeMicro.new(self, tones)
	var round_3 := sea_round()
	drift(1, 200, {"room": Vector3(10, 7, 12), "middle": Vector3(0, -3.5, -5), "large": 0.028, "colour": Color(0.85, 1.0, 0.80)})
	tell(_set, {"sea": 6.0, "water": (sea_here["water"] as Color).lerp(Color(0.04, 0.17, 0.13), 0.62), "murk": 0.12, "beams": 0.35})
	shot(11.4, {"sea": true, "look": {"ambient": [Color(0.5, 0.7, 0.7), 1.0], "glow": 0.55, "blur": 0.13}, "fov": 46.0, "focus": [[0.0, 7.0], [2.2, 3.7], [12.0, 3.0]], "deep": 0.45, "sway": 0.7,
		"eye": [[0.0, Vector3(-0.5, 0.25, 2.6)], [2.6, Vector3(-0.12, 0.06, 0.45)], [13.0, Vector3(0.22, -0.06, -0.55)]],
		"at": [[0.0, Vector3(0.0, 0.0, -4.0)], [2.6, Vector3(0.14, 0.02, -3.4)], [13.0, Vector3(0.10, 0.03, -3.4)]], "roll": [[0.0, 0.10], [13.0, -0.06]],
		"step": func(u: float, _d: float) -> void:
			micro.move(u)
			round_3.position = _eye})

	# And back among what they built, from low down, with the day overhead.
	var last: Dictionary = [
		{"fov": 56.0, "eye": [[0.0, Vector3(-2.3, 0.55, 3.1)], [26.0, Vector3(1.7, 0.95, 2.3)]], "at": [[0.0, Vector3(0.6, 1.45, -3.6)], [26.0, Vector3(0.2, 1.15, -4.0)]]},
		{"fov": 62.0, "eye": [[0.0, Vector3(1.1, 0.55, 2.6)], [26.0, Vector3(-0.7, 1.10, 1.0)]], "at": [[0.0, Vector3(-0.6, 2.5, -3.6)], [26.0, Vector3(0.0, 2.7, -4.4)]]},
		{"fov": 58.0, "eye": [[0.0, Vector3(-1.9, 0.95, 1.5)], [26.0, Vector3(1.9, 1.15, 0.2)]], "at": [[0.0, Vector3(0.8, 0.85, -4.6)], [26.0, Vector3(0.2, 0.75, -5.4)]]}][form]
	last.merge({"set": reef, "sea": true, "look": day, "again": 0.0, "still": 8.0, "sway": 0.6, "step": reef_step})
	shot(24.4, last)
	words = [[0.8, 6.4, of["says"]], [6.4, 11.4, "A living mat, no thicker than a leaf"],
		[11.4, 24.4, "Its builders: each too small to see, and dividing"], [24.4, INF, of["says"]]]


# Single mounds on open sand, one of them where the camera comes down.
func _mounds(rock: Material, bed: Callable) -> void:
	var hero := Vector3(0.62, 0.0, -1.6)
	stand(LifeStage.model("microbes", "Mound_A"), rock, Transform3D(Basis(Vector3.UP, 0.7).scaled(Vector3.ONE * 1.15), hero + Vector3.UP * (float(bed.call(hero.x, hero.z)) - 0.03)))
	var set_down: Array[Vector3] = [hero]
	var tries := 0
	while set_down.size() < 58 and tries < 900:
		tries += 1
		var p := Vector3(_rng.randf_range(-13, 13), 0, _rng.randf_range(-22, 7))
		var clear := absf(p.x - 0.1) > (0.95 if p.z > -0.9 else 0.3)
		for q in set_down:
			clear = clear and p.distance_to(q) > 1.05
		if not clear:
			continue
		set_down.append(p)
		var size := _rng.randf_range(0.55, 1.5) if p.z < -3.0 else _rng.randf_range(0.5, 1.05)
		var which: String = ["Mound_A", "Mound_B", "Mound_B", "Mound_C"][_rng.randi() % 4]
		stand(LifeStage.model("microbes", which), rock, spot(p.x, p.z, float(bed.call(p.x, p.z)) - 0.05 * size, size * (1.5 if which == "Mound_C" else 1.0), 0.10))


# Columns that have kept up with a sea that rose, in groups with sand between them.
func _columns(rock: Material, bed: Callable) -> void:
	var groups := [Vector2(-1.9, -1.6), Vector2(1.7, -2.6), Vector2(-0.6, -5.6), Vector2(2.6, 1.6), Vector2(-3.4, 2.2)]
	for i in 26:
		groups.append(Vector2(_rng.randf_range(-14.0, 14.0), _rng.randf_range(-22.0, -5.0)))
	for i in groups.size():
		var tall: float = _rng.randf_range(0.8, 1.2) * (1.0 if i > 4 else [1.05, 1.2, 1.15, 0.75, 0.9][i])
		var stands := _rng.randi_range(4, 7)
		for k in stands:
			var off := Vector2.from_angle(k * 2.39996 + i) * 0.40 * sqrt(float(k))
			var p: Vector2 = groups[i] + off * _rng.randf_range(0.9, 1.25)
			if absf(p.x) < 0.55 and p.y > -4.2:
				continue
			var thick := _rng.randf_range(0.55, 0.85) * (1.0 - 0.07 * k)
			var high: float = tall * _rng.randf_range(2.6, 3.9) * (1.0 - 0.11 * k)
			var b := Basis(Vector3(_rng.randf_range(-1, 1), 0, _rng.randf_range(-1, 1)).normalized(), 0.05) * Basis(Vector3.UP, _rng.randf() * TAU)
			stand(LifeStage.model("microbes", "Mound_A"), rock, Transform3D(b * Basis.from_scale(Vector3(thick, high, thick)), Vector3(p.x, float(bed.call(p.x, p.y)) - 0.06, p.y)))
		# The young ones at their feet.
		for k in 2:
			var p: Vector2 = groups[i] + Vector2.from_angle(_rng.randf() * TAU) * _rng.randf_range(0.9, 1.4)
			if absf(p.x) > 0.6:
				stand(LifeStage.model("microbes", "Mound_C"), rock, spot(p.x, p.y, float(bed.call(p.x, p.y)) - 0.03, _rng.randf_range(0.7, 1.2), 0.1))


# Low domes grown into each other in long banks across the light, with lanes of sand where the tide runs.
func _reef(rock: Material, bed: Callable) -> void:
	for bank in 9:
		var z0 := 3.4 - 2.7 * bank
		var x := -11.0 - 0.6 * bank
		while x < 11.0 + 0.6 * bank:
			x += _rng.randf_range(0.75, 1.10)
			var z := z0 + 0.55 * sin(x * 0.55 + bank * 1.7) + _rng.randf_range(-0.25, 0.25)
			if noise(x * 0.22 + bank * 5.0, 3.0) < -0.26:
				continue
			for k in 2:
				var q := Vector2(x + _rng.randf_range(-0.2, 0.2), z + 0.62 * (k - 0.5) + _rng.randf_range(-0.12, 0.12))
				var size := _rng.randf_range(1.05, 1.65)
				var high := size * _rng.randf_range(0.85, 1.15)
				# Sunk to where they are widest, so that they close up.
				stand(LifeStage.model("microbes", ["Mound_B", "Mound_B", "Mound_C"][_rng.randi() % 3]), rock, Transform3D(Basis(Vector3.UP, _rng.randf() * TAU).scaled(Vector3(size * 1.3, high, size * 1.3)), Vector3(q.x, float(bed.call(q.x, q.y)) - 0.24 * high, q.y)))
