# Life in many cells, and how it came ashore: colonies that divide the work, a sea floor full of plans of
# body, the largest of them overhead; then the edge of the water, the first plants on it, and the first
# animal to walk out. Which sea, which shore and who walks out follow the place (LifeCasting).
extends LifeScene

# What the shore is made of: [surfaces, how much of the second, sand's ribs, stones, how steep, water].
const SHORES := {
	"beach": {"a": SAND, "b": GRAVEL, "mixed": 0.24, "stones": 7, "size": 0.16, "steep": 0.075, "rock": Color(1.0, 0.93, 0.82)},
	"rocks": {"a": GRAVEL, "b": STONE, "mixed": 0.55, "stones": 34, "size": 0.42, "steep": 0.105, "rock": Color(0.92, 0.90, 0.88)},
	"shingle": {"a": GRAVEL, "b": [4, Color(0.34, 0.35, 0.36)], "mixed": 0.45, "stones": 22, "size": 0.20, "steep": 0.115, "rock": Color(0.72, 0.76, 0.82)},
	"river": {"a": MUD, "b": CLAY, "mixed": 0.40, "stones": 6, "size": 0.18, "steep": 0.060, "rock": Color(0.80, 0.74, 0.62)},
	"ashen": {"a": [3, Color(0.17, 0.155, 0.15)], "b": [5, Color(0.22, 0.17, 0.15)], "mixed": 0.40, "stones": 24, "size": 0.32, "steep": 0.085, "rock": Color(0.42, 0.38, 0.37)},
}
const ASHORE := 19.0           # when the wave takes the picture out of the sea

var _warm := 0.0
var _deep := {}
var _swimmer: Dictionary
var _hue := 0.0


func build() -> void:
	opens = LifeStage.SEA_LINE
	closes = LifeStage.WAVE
	hear = [0.05, 0.0, 0.46, 0.0]
	turns = [{"at": ASHORE, "kind": LifeStage.WAVE}]
	_warm = smoothstep(6.0, 27.0, float(world["temp_c"]))
	_deep = LifeCasting.sea(world)
	_hue = _rng.randf_range(-0.45, 0.45)
	_colonies()
	_garden()
	_shore()


# --- In the water ----------------------------------------------------------------------------------------------

func _colonies() -> void:
	stage_set()
	var green := Color(0.60, 0.90, 0.38).lerp(Color(0.42, 0.86, 0.66), 1.0 - _warm)
	var veil := mat("life_cell", {"skin": green.lerp(Color.WHITE, 0.25), "within": Color(0.02, 0.10, 0.07), "knot": Color(0.05, 0.16, 0.10)})
	var cell := mat("life_cell", {"skin": green, "within": Color(0.06, 0.34, 0.10), "knot": Color(0.95, 1.0, 0.55)})
	var gold := mat("life_cell", {"skin": Color(0.98, 0.76, 0.42), "within": Color(0.40, 0.18, 0.04), "knot": Color(1.0, 0.92, 0.70)})
	var ball := SphereMesh.new()
	ball.radius = 1.0
	ball.height = 2.0
	ball.radial_segments = 40
	ball.rings = 20
	var bead := LifeStage.model("microbes", "Cell_Ball")
	var groups := []
	var colony := func(at: Vector3, size: float, count: int, m: Material, under: Node3D) -> Node3D:
		var n := Node3D.new()
		(under if under != null else _set).add_child(n)
		n.position = at
		n.scale = Vector3.ONE * size
		var spots := []
		for i in count:
			var y := 1.0 - 2.0 * (i + 0.5) / count
			var a := i * 2.39996
			var r := sqrt(1.0 - y * y)
			spots.append([Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * 0.075 * _rng.randf_range(0.8, 1.25)), Vector3(cos(a) * r, y, sin(a) * r) * 0.965), _rng.randf()])
		var many := strew(bead, m, spots, false)
		_set.remove_child(many)
		n.add_child(many)
		stand(ball, veil, Transform3D.IDENTITY, n, false)
		return n
	var hero: Node3D = colony.call(Vector3(0.35, 0.0, -4.2), 1.05, 260, cell, null)
	var young := []
	for i in 5:
		var a := i * 2.4
		young.append([colony.call(Vector3(cos(a) * 0.48, 0.42 * sin(i * 1.9), sin(a) * 0.45), 0.24 + 0.05 * _rng.randf(), 60, cell, hero), Vector3(cos(a), 0.7 * sin(i * 1.9), sin(a)).normalized()])
	groups.append([hero, Vector3(0.35, 0.0, -4.2), 0.3])
	for i in 13:
		var deep := lerpf(-6.0, -20.0, i / 12.0)
		var p := Vector3(_rng.randf_range(-0.6, 0.6) * absf(deep), _rng.randf_range(-0.32, 0.32) * absf(deep), deep)
		groups.append([colony.call(p, _rng.randf_range(0.45, 1.0), 120, cell if i % 3 != 1 else gold, null), p, _rng.randf()])
	# Others keep together otherwise: rings of cells about a middle, and strings of them.
	var rod := LifeStage.model("microbes", "Cell_Rod")
	for i in 9:
		var p := Vector3([-2.0, 2.6, -1.1, 3.6, -4.4, 1.6, -3.0, 5.0, 0.2][i], [0.9, -0.95, -1.35, 1.3, -0.4, 1.9, 2.3, 0.2, -2.4][i], [-4.2, -5.0, -3.4, -7.0, -8.0, -8.5, -9.0, -10.0, -7.5][i])
		var n := Node3D.new()
		_set.add_child(n)
		n.position = p
		var spots := []
		if i % 2 == 0:
			for k in 16:
				var y := 1.0 - 2.0 * (k + 0.5) / 16
				var a := k * 2.39996
				var d := Vector3(cos(a) * sqrt(1 - y * y), y, sin(a) * sqrt(1 - y * y))
				spots.append([Transform3D(Basis(Quaternion(Vector3.RIGHT, d)).scaled(Vector3.ONE * 0.17), d * 0.24), _rng.randf()])
		else:
			for k in 11:
				spots.append([Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * 0.15), Vector3((k - 5) * 0.235, 0.13 * sin(k * 0.9), 0.10 * cos(k * 0.7))), _rng.randf()])
		var many := strew(rod if i % 2 == 0 else bead, gold if i % 4 != 3 else cell, spots, false)
		_set.remove_child(many)
		n.add_child(many)
		groups.append([n, p, _rng.randf()])
	var round_1 := sea_round()
	drift(1, 260, {"room": Vector3(12, 8, 14), "middle": Vector3(0, -4, -6), "large": 0.022, "colour": Color(0.9, 1.0, 0.85)})
	tell(_set, {"sea": 6.0, "water": (_deep["water"] as Color).lerp(Color(0.02, 0.20, 0.27), 0.4), "murk": 0.075, "beams": 0.9, "toward_sun": LifeCasting.way(-30.0, 65.0)})
	shot(0.0, {"sea": true, "look": {"ambient": [Color(0.6, 0.8, 0.8), 1.0], "glow": 0.5, "blur": 0.13}, "fov": 44.0, "focus": [[0.0, 5.5], [2.0, 4.0], [6.0, 3.4]], "deep": 0.5, "sway": 0.6,
		"eye": [[0.0, Vector3(-1.2, 0.5, 1.9)], [6.0, Vector3(-0.15, 0.05, -0.55)]], "at": [[0.0, Vector3(0.0, 0.0, -4.0)], [6.0, Vector3(0.30, 0.0, -4.2)]], "roll": [[0.0, -0.08], [6.0, 0.05]],
		"step": func(u: float, _d: float) -> void:
			round_1.position = _eye
			for g: Array in groups:
				var own: float = g[2]
				var n: Node3D = g[0]
				n.position = (g[1] as Vector3) + Vector3(sin(u * 0.3 + own * 9.0), cos(u * 0.23 + own * 7.0), 0.0) * 0.12
				n.basis = (Basis(Vector3(0.3, 1.0, own - 0.5).normalized(), u * (0.35 + 0.35 * own) + own * 9.0)).scaled(Vector3.ONE * n.basis.get_scale().x)
			# The young ones it carries leave it.
			for i in young.size():
				var out := smoothstep(1.6 + 0.5 * i, 5.4 + 0.5 * i, u)
				(young[i][0] as Node3D).position = (young[i][1] as Vector3) * lerpf(0.50, 1.75, out)})


# Rows of what stands on a sea floor, thicker in drifts: [mesh, how many, least and most size]..
func _garden() -> void:
	var floor_set := stage_set()
	var sea_m := 11.0
	var bed := func(x: float, z: float) -> float:
		return 0.9 * noise(x * 0.055 + 3.0, z * 0.055) + 0.30 * noise(x * 0.21, z * 0.21) + 0.04 * noise(x * 1.1, z * 1.1)
	var film := Color(0.36, 0.30, 0.17).lerp(Color(0.20, 0.27, 0.20), 1.0 - _warm)
	sheet(bed, ground_mat([3, Color(0.44, 0.39, 0.30)], [5, Color(0.36, 0.31, 0.26)], {"mixed": 0.42, "ripples": 0.8, "film": 0.36, "film_colour": film, "tile_m": 1.7}), 110.0, 170, Vector2(0, -14), 1.7)
	var stony := mat("life_rock", {"film": 0.55, "film_colour": film * 0.9, "film_other": Color(0.34, 0.16, 0.13), "detail_m": 0.6, "tint": Color(0.85, 0.82, 0.78)})
	for r in [[-3.4, -4.6, 1.3, "Rock_A"], [4.2, -7.4, 1.9, "Rock_C"], [-7.5, -11.0, 2.4, "Rock_B"], [2.3, -1.3, 0.55, "Rock_B"], [9.0, -15.0, 3.2, "Rock_A"], [-1.6, -13.0, 1.6, "Rock_C"], [-13.0, -20.0, 4.0, "Rock_A"]]:
		stand(LifeStage.model("pioneers", r[3]), stony, spot(r[0], r[1], float(bed.call(r[0], r[1])) - 0.3 * r[2], r[2], 0.2))
	var soft := mat("life_swim", {"sway": 0.16, "gloss": 0.35, "hue": _hue, "other": 0.35})
	var stiff := mat("life_swim", {"sway": 0.03, "gloss": 0.35, "hue": _hue * 1.6, "other": 0.45})
	# Warm seas are full of leaves and vessels, cold ones of lilies and branches.
	var plan := [["Frond_A", 30, 0.8, 1.7, soft, 0.9 + 0.5 * _warm], ["Frond_B", 26, 0.7, 1.5, soft, 0.6 + 0.8 * _warm], ["Cup_A", 15, 0.8, 1.6, stiff, 0.4 + 0.8 * _warm], ["Cup_B", 11, 0.8, 1.5, stiff, 1.0],
		["Bush_A", 16, 0.8, 1.6, stiff, 1.2 - 0.5 * _warm], ["Bush_B", 20, 0.7, 1.4, stiff, 1.2 - 0.4 * _warm], ["Lily_A", 24, 0.8, 1.6, soft, 1.5 - 0.9 * _warm], ["Lily_B", 24, 0.8, 1.5, soft, 1.4 - 0.7 * _warm]]
	for i in plan.size():
		var it: Array = plan[i]
		var spots := []
		var want := int(it[1] * it[5])
		for t in want * 14:
			if spots.size() >= want:
				break
			var z := _rng.randf_range(-24.0, 2.0)
			var x := _rng.randf_range(-0.66, 0.66) * (6.5 - z)
			if noise(x * 0.16 + i * 7.3, z * 0.16) < 0.06 or (absf(x - 0.25) < 0.75 and z > -4.5) or Vector2(x, z - 1.5).length() < 1.7 \
					or off_way(x, z, [Vector2(1.5, -1.2), Vector2(1.2, -2.2), Vector2(0.7, -3.6)]) < 1.35:      # (where the giant comes)
				continue
			spots.append([spot(x, z, float(bed.call(x, z)) - 0.03, _rng.randf_range(it[2], it[3]), 0.12), _rng.randf()])
		if not spots.is_empty():
			strew(LifeStage.model("seafloor", it[0]), it[4], spots)
	# Set by hand, where the camera goes by.
	for h in [["Frond_A", -1.25, -0.9, 1.25, soft], ["Frond_A", -1.75, -1.7, 1.0, soft], ["Lily_A", 1.55, -2.4, 1.2, soft], ["Cup_A", 1.30, -0.9, 0.9, stiff], ["Bush_A", -0.95, -3.0, 1.1, stiff], ["Frond_B", 1.95, -1.9, 1.3, soft], ["Bush_B", -1.35, 0.25, 0.8, stiff]]:
		var it := stand(LifeStage.model("seafloor", h[0]), h[4], spot(h[1], h[2], float(bed.call(h[1], h[2])) - 0.02, h[3]))
		it.set_instance_shader_parameter("phase", _rng.randf() * 9.0)

	# A walker of the floor, a hunter over it and what it hunts, shells that hang in the water, bells above.
	var plates := mat("life_swim", {"gloss": 0.6, "steps": 0.05, "hue": _hue * 0.6})
	var crawlers := []
	for c in [[Vector2(1.55, -0.35), Vector2(-1.5, 0.35), 0.46, 0.085], [Vector2(-0.4, -2.6), Vector2(2.4, -3.5), 0.38, 0.07], [Vector2(-2.6, -2.0), Vector2(0.6, -5.6), 0.34, 0.06]]:
		var n := Node3D.new()
		_set.add_child(n)
		stand(LifeStage.model("swimmers", "Shield"), mat("life_swim", {"gloss": 0.62, "hue": _hue * 0.6}), Transform3D.IDENTITY, n)
		var legs := stand(LifeStage.model("swimmers", "Shield_Legs"), plates, Transform3D.IDENTITY, n)
		crawlers.append([n, legs, c])
	var hunter := stand(LifeStage.model("swimmers", "Paddler"), mat("life_swim", {"flap": 0.055, "beat": 7.0, "gloss": 0.6, "hue": _hue}), Transform3D.IDENTITY)
	var way_hunter := [[0.0, Vector3(5.2, 2.6, -8.0)], [2.6, Vector3(2.4, 1.7, -4.6)], [4.6, Vector3(0.1, 1.15, -2.7)], [6.4, Vector3(-2.5, 1.35, -2.3)], [9.0, Vector3(-6.5, 2.2, -4.0)]]
	var fish := mat("life_swim", {"reach": 0.075, "waves": 0.95, "beat": 13.0, "gloss": 0.85, "pearly": 0.7, "pearl": Color.from_hsv(fposmod(0.52 + _hue * 0.2, 1.0), 0.45, 0.85), "other": 0.3})
	var shoal := Shoal.new(self, LifeStage.model("swimmers", "Darter"), fish, 44, [[-6.0, Vector3(8.0, 3.4, -13.0)], [0.0, Vector3(3.4, 1.9, -6.6)], [2.0, Vector3(1.4, 1.25, -4.4)], [3.6, Vector3(-0.9, 1.0, -3.4)], [5.4, Vector3(-3.6, 1.9, -4.4)], [9.0, Vector3(-9.0, 4.0, -9.0)], [15.0, Vector3(-20.0, 5.0, -16.0)]], Vector3(0.85, 0.5, 2.0), 0.24)
	var over := Shoal.new(self, LifeStage.model("swimmers", "Darter"), fish, 70, [[-6.0, Vector3(-14.0, 3.0, -14.0)], [0.0, Vector3(-7.0, 3.4, -10.5)], [3.0, Vector3(-1.4, 3.4, -8.0)], [4.6, Vector3(2.6, 2.9, -6.6)], [6.4, Vector3(6.5, 3.8, -7.6)], [12.0, Vector3(18.0, 5.0, -14.0)]], Vector3(1.5, 0.9, 3.0), 0.26)
	var shells := []
	var shell_mat := mat("life_swim", {"gloss": 0.55, "hue": _hue * 0.8, "sway": 0.02})
	for c in [[Vector3(-3.2, 1.9, -6.2), 1.5, 0.5], [Vector3(3.9, 2.7, -9.5), 2.1, 2.2], [Vector3(-6.0, 3.3, -11.0), 1.8, 4.0]]:
		shells.append([stand(LifeStage.model("swimmers", "Cone"), shell_mat, Transform3D.IDENTITY), c])
	var bells := []
	var bell_mat := mat("life_jelly", {"tint": Color(1.0, 0.92, 0.95), "glow": 1.1})
	for i in 11 if _warm > 0.35 else 6:
		var p := Vector3(_rng.randf_range(-9.0, 9.0), _rng.randf_range(3.6, 7.2), _rng.randf_range(-16.0, -5.0))
		var bell := stand(LifeStage.model("swimmers", "Jelly"), bell_mat, Transform3D.IDENTITY, null, false)
		bell.set_instance_shader_parameter("phase", _rng.randf())
		bells.append([bell, p, _rng.randf_range(0.35, 0.85), _rng.randf()])
	var round_2 := sea_round()
	drift(1, 420, {"room": Vector3(18, 7, 20), "middle": Vector3(0, 0, -6), "large": 0.011, "colour": Color(0.85, 0.95, 0.9), "share": 0.9})
	var clear := {"sea": sea_m, "water": _deep["water"], "murk": 0.052 + 0.35 * maxf(float(_deep["murk"]) - 0.07, 0.0), "beams": 1.15, "fade": 0.36}
	tell(floor_set, clear)
	var day := {"sun": [LifeCasting.way(-28.0, 64.0), Color(1.0, 0.98, 0.90), 3.4], "ambient": [Color(0.40, 0.66, 0.72), 1.15], "shadow_m": 26.0, "glow": 0.45, "far": 160.0, "blur": 0.09}
	var life := func(u: float) -> void:
		round_2.position = _eye
		for c: Array in crawlers:
			var a: Vector2 = c[2][0]
			var b: Vector2 = c[2][1]
			var gone := u * float(c[2][3])
			var p := a + (b - a).normalized() * gone
			var way := (b - a).normalized()
			var n: Node3D = c[0]
			var y0: float = bed.call(p.x, p.y)
			var y1: float = bed.call(p.x + way.x * 0.15, p.y + way.y * 0.15)
			n.transform = Transform3D(Basis.looking_at(Vector3(way.x * 0.15, y1 - y0, way.y * 0.15).normalized(), Vector3.UP).scaled(Vector3.ONE * float(c[2][2])), Vector3(p.x, y0 + 0.004, p.y))
			(c[1] as MeshInstance3D).set_instance_shader_parameter("phase", gone / float(c[2][2]) * 40.0)
		for c: Array in shells:
			var plan_: Array = c[1]
			var puff := fposmod(u * 0.3 + float(plan_[2]), 1.0)
			var gone := floorf(u * 0.3 + float(plan_[2])) - floorf(float(plan_[2])) + 1.0 - pow(1.0 - puff, 3.0)
			var d := Vector3(cos(float(plan_[2])), 0.10, sin(float(plan_[2]) * 1.3)).normalized()
			(c[0] as Node3D).transform = Transform3D(Basis.looking_at(-d, Vector3.UP).scaled(Vector3.ONE * float(plan_[1])), (plan_[0] as Vector3) + d * gone * 0.35)
		for b: Array in bells:
			(b[0] as Node3D).transform = Transform3D(Basis.from_euler(Vector3(0.25 * sin(u * 0.2 + float(b[3]) * 9.0), float(b[3]) * 9.0, 0.2)).scaled(Vector3.ONE * float(b[2])), (b[1] as Vector3) + Vector3(0.1 * u, 0.10 * u + 0.06 * sin(u * 2.6 + float(b[3]) * 6.0), 0.0))
	shot(5.2, {"sea": true, "look": day, "fov": [[0.0, 46.0], [7.6, 52.0]], "sway": 0.5, "focus": [[0.0, 2.2], [2.6, 3.6], [7.6, 5.0]], "deep": 0.8,
		"eye": [[0.0, Vector3(0.55, 0.62, 2.7)], [3.0, Vector3(0.38, 0.72, 1.5)], [7.6, Vector3(-0.10, 1.15, -0.6)]], "at": [[0.0, Vector3(0.10, 0.62, -1.2)], [3.0, Vector3(0.0, 0.85, -2.6)], [7.6, Vector3(-0.6, 1.55, -5.0)]],
		"step": func(u: float, _d: float) -> void:
			life.call(u)
			giant_away()
			follow(hunter, way_hunter, u + 0.6, 1.15)
			shoal.move(u + 0.6)
			over.move(u - 2.0)})

	# The largest thing alive goes over, and takes the light with it for a moment.
	_giant = stand(LifeStage.model("swimmers", "Giant"), mat("life_swim", {"reach": 0.050, "waves": 0.62, "beat": 1.5, "gloss": 0.45, "hue": _hue * 0.35}), Transform3D.IDENTITY)
	tell(floor_set, clear)
	var way_giant := [[0.0, Vector3(-9.5, 6.4, -25.0)], [3.4, Vector3(-3.0, 5.2, -11.0)], [6.8, Vector3(1.6, 4.8, 1.5)], [10.0, Vector3(5.0, 5.4, 14.0)]]
	var high := day.duplicate()
	high["shadow_m"] = 40.0
	shot(12.6, {"sea": true, "look": high, "fov": 62.0, "sway": 0.4,
		"eye": [[0.0, Vector3(1.5, 0.85, -1.2)], [3.6, Vector3(1.2, 1.25, -2.2)], [7.0, Vector3(0.7, 3.3, -3.6)]], "at": [[0.0, Vector3(-3.2, 4.0, -12.0)], [3.0, Vector3(-1.0, 4.6, -9.0)], [5.0, Vector3(0.6, 6.2, -6.4)], [7.0, Vector3(0.7, 10.0, -7.2)]],
		"step": func(u: float, _d: float) -> void:
			life.call(u + 7.4)
			hunter.position.y = -50.0
			follow(_giant, way_giant, u, 11.5, 0.25)
			shoal.move(u + 9.0)
			over.move(u + 1.2)})


var _giant: MeshInstance3D

func giant_away() -> void:
	if _giant != null:
		_giant.position = Vector3(-14.0, 6.4, -46.0)


# --- At its edge -------------------------------------------------------------------------------------------------------

func _shore() -> void:
	var make: String = part["make"] if SHORES.has(part["make"]) else "beach"
	var of: Dictionary = SHORES[make]
	var fresh := make == "river"
	facing = float(world["coast_at"]) if float(world["coast_km"]) < 60.0 and not fresh else (float(world["river_at"]) if fresh else float(world["land_at"]) + PI)
	# The hour: the sun ahead and to one side, behind the camera, or low over the water.
	var hour: Array = [[62.0, 19.0], [124.0, 34.0], [27.0, 8.5]][_one_of(3, 12)]
	var day := LifeCasting.air(world, hour[0], hour[1], 0.0, {"air": {"mist": 0.0025, "mist_high": 1.4}})
	var steep: float = of["steep"]
	var beach := stage_set()
	var rough := 1.0 if make in ["rocks", "ashen", "shingle"] else 0.45
	var rise := func(x: float, z: float) -> float:
		var y := steep * z + 0.012 * noise(x * 2.2, z * 2.2) * rough + 0.004 * noise(x * 9.0, z * 9.0)
		y += 0.10 * noise(x * 0.35 + 4.0, z * 0.35) * smoothstep(0.3, 2.2, absf(z)) * (0.4 + rough)
		return y + 0.16 * smoothstep(2.5, 9.0, z) + 0.9 * smoothstep(7.0, 26.0, z) * (0.6 + 0.6 * noise(x * 0.06, z * 0.06))
	var wide := 30.0
	var lie := height_map(rise, wide, 512, Vector2(0, -4.0))
	var wash_high := 0.105 * steep / 0.075 if not fresh else 0.022
	var waves := lie.duplicate()
	waves.merge({"level": 0.0, "wash_high": wash_high, "wash_s": 6.4, "wash_edge": 0.0, "swell": 0.085 if not fresh else 0.012, "swell_m": 2.3})
	var ground := ground_mat(LifeCasting.sand(world) if make == "beach" else of["a"], of["b"], {"mixed": of["mixed"], "tile_m": 0.8, "patch_m": 0.55, "washed": true})
	sheet(rise, ground, 90.0, 260, Vector2(0, 0.4), 2.3)
	var blue: Color = _deep["water"]
	var sea := mat("life_water", {"shallow": blue.lerp(Color(0.55, 0.62, 0.52), 0.45) if not fresh else Color(0.30, 0.25, 0.15), "deep_water": blue.darkened(0.45) if not fresh else Color(0.12, 0.10, 0.055), "clear_m": 0.55 if not fresh else 0.16,
		"wave_m": 0.55, "chop": 0.8, "foam": 1.0 if not fresh else 0.25})
	sheet(func(_x, _z): return 0.0, sea, 900.0, 300, Vector2(0, -3.0), 3.6)
	far_land(day["air"], {"life": 0.10, "near": 34.0, "base": 0.0, "steepest": 9.0, "sea_ahead": 1500.0 if not fresh else 60.0})
	var film := Color(0.20, 0.27, 0.10)
	var rock := mat("life_rock", {"detail_m": 0.22, "film": 0.36, "film_colour": film, "film_other": Color(0.42, 0.30, 0.10), "tint": of["rock"]})
	var stones: Array[Vector3] = []
	for i in int(of["stones"]):
		var x := _rng.randf_range(-5.5, 5.5)
		var z := _rng.randf_range(-3.0, 4.5)
		var big := float(of["size"]) * _rng.randf_range(0.35, 1.5)
		if (absf(x + 0.1) < 0.95 and z > -2.2 and z < 2.6) or off_way(x, z, [Vector2(-1.75, 1.75), Vector2(-2.05, 2.10), Vector2(-2.35, 1.70)]) < 0.35 + 1.2 * big:
			continue
		stones.append(Vector3(x, z, big))
		stand(LifeStage.model("pioneers", ["Rock_A", "Rock_B", "Rock_C"][i % 3]), rock, spot(x, z, float(rise.call(x, z)) - 0.3 * big, big, 0.3))
	for r in [[-0.62, 0.42, 0.10, "Rock_A"], [0.66, 0.20, 0.15, "Rock_C"], [0.50, 0.86, 0.055, "Rock_B"], [-0.34, 0.98, 0.045, "Rock_B"], [-1.05, 1.10, 0.20, "Rock_C"], [1.15, 1.05, 0.22, "Rock_A"]]:
		var big: float = r[2] * (0.7 + 0.6 * rough)
		stand(LifeStage.model("pioneers", r[3]), rock, spot(r[0], r[1], float(rise.call(r[0], r[1])) - 0.28 * big, big, 0.3))
	# The plants: above where the waves reach.
	var chill := float(world["temp_c"]) < 9.0
	var low := mat("life_plant", {"size": 0.0})
	var tall := mat("life_plant", {"size": 0.085, "wind": 1.2})
	var many := 0.7 if chill else 1.0
	for plan in [["Ribbon_A", 60, 0.8, 1.4, low], ["Moss_A", 40, 0.7, 1.4, low], ["Moss_B", 70, 0.7, 1.4, low], ["Stalks_A", 84, 0.8, 1.35, tall], ["Stalks_B", 110, 0.8, 1.4, tall]]:
		var spots := []
		for t in int(plan[1] * many) * 14:
			if spots.size() >= int(plan[1] * many):
				break
			var x := _rng.randf_range(-2.6, 2.6)
			var z := _rng.randf_range(0.62, 3.4)
			if noise(x * 1.5 + (7.0 if String(plan[0]).begins_with("Stalks") else 0.0), z * 1.5) < -0.02 or absf(x - _walk(z)) < 0.17 \
					or off_way(x, z, [Vector2(-0.62, 2.15), Vector2(-0.40, 1.72)]) < (0.34 if plan[4] == tall else 0.22) \
					or (plan[4] == tall and Vector2(x - 0.62, z - 0.98).length() < 0.36):      # (where the camera lies low)
				continue
			spots.append([spot(x, z, float(rise.call(x, z)) - 0.002, _rng.randf_range(plan[2], plan[3])), clampf(0.5 + 0.5 * noise(x * 1.1, z * 1.1) + _rng.randf_range(-0.3, 0.3), 0.0, 1.0)])
		strew(LifeStage.model("pioneers", plan[0]), plan[4], spots)
	drift(4, 30, {"room": Vector3(2.4, 0.4, 2.0), "middle": Vector3(0, 0.12, 0.6), "large": 0.0018, "colour": Color(1.0, 0.95, 0.8)})
	tell(beach, day["air"])
	tell(beach, waves)

	# Who comes: out in a run, a wait, back a little as the next wave comes, and then up.
	var hide := mat("life_swim", {"gloss": 0.72, "hue": _hue * 0.4})
	var out_z := -1.75
	var walkers: Array[LifeScuttler] = []
	var line := func(d: float) -> Vector2: return Vector2(_walk(out_z + d), out_z + d)
	# Out of a river, something with a backbone; out of the sea, something with a shell.
	var lobes: ShaderMaterial = null
	if fresh:
		hide = mat("life_swim", {"gloss": 0.88, "hue": _hue * 0.3, "reach": 0.022, "waves": 0.6, "beat": 2.2})
		lobes = mat("life_swim", {"gloss": 0.8, "hue": _hue * 0.3})
	var kind: GDScript = LifeMudwalker if fresh else LifeScuttler
	var large := 1.75 if fresh else 1.0
	walkers.append(kind.new(self, hide, {"path": line, "high": rise, "size": 0.36 * large, "lobes": lobes,
		"goes": [[0.0, 0.0], [1.6, 0.62], [2.4, 0.66], [4.6, 1.22], [5.6, 1.24], [7.9, 1.72], [9.6, 1.74], [14.0, 2.30], [17.5, 2.32], [23.0, 2.80], [30.0, 2.84], [38.0, 3.50], [46.0, 3.55]]}))
	for k in 2:
		var side := -1.0 if k == 0 else 1.0
		var from := -1.8 - 0.4 * k
		var other := func(d: float) -> Vector2: return Vector2(side * 1.45 + 0.20 * sin(d * 2.0 + k) - side * 0.16 * d, from + d)
		walkers.append(kind.new(self, hide, {"path": other, "high": rise, "size": (0.27 + 0.05 * k) * large, "lobes": lobes,
			"goes": [[7.0 + 4.0 * k, 0.0], [12.0 + 4.0 * k, 0.95], [15.0 + 4.0 * k, 1.0], [21.0 + 4.0 * k, 1.75], [27.0 + 4.0 * k, 1.8], [40.0 + 4.0 * k, 2.8]]}))
	tell(beach, day["air"])
	var clock := func(u: float) -> void:
		tell(beach, {"wash_clock": u})
	var look := {"sky": day["sky"], "sun": day["sun"], "sky_light": 1.0, "fill": 0.12, "shadow_m": 9.0, "ssao": 0.06, "near": 0.02, "blur": 0.12, "glow": 0.3}
	shot(ASHORE, {"look": look, "fov": 36.0, "focus": [[0.0, 0.75], [6.2, 0.62]], "deep": 0.28, "sway": 0.7,
		"eye": [[0.0, Vector3(-0.62, 0.36, 2.15)], [6.2, Vector3(-0.40, 0.235, 1.72)]], "at": [[0.0, Vector3(0.05, 0.06, 0.7)], [6.2, Vector3(0.02, 0.125, 0.9)]],
		"step": func(u: float, _d: float) -> void:
			clock.call(u + 1.0)
			low.set_shader_parameter("grown", smoothstep(0.2, 4.0, u))
			tall.set_shader_parameter("grown", clampf((u - 0.9) / 5.0, 0.0, 1.0))
			for w in walkers:
				w.move(0.0)})
	# Low by the water, looking out to sea at what is on its way.
	var low_look := look.duplicate()
	low_look["blur"] = 0.09
	shot(ASHORE + 6.2, {"look": low_look, "fov": [[0.0, 34.0], [8.3, 40.0]], "focus": [[0.0, 1.9], [3.6, 1.35], [8.3, 1.25]], "deep": 0.38, "sway": 0.8,
		"eye": [[0.0, Vector3(0.52, 0.150, 1.02)], [3.6, Vector3(0.56, 0.165, 0.96)], [8.3, Vector3(0.78, 0.235, 1.25)]], "at": [[0.0, Vector3(0.0, 0.0, -1.0)], [3.6, Vector3(0.0, 0.03, -0.35)], [8.3, Vector3(0.02, 0.10, 0.12)]],
		"step": func(u: float, _d: float) -> void:
			clock.call(u + 7.2)
			_all_grown(low, tall)
			for w in walkers:
				w.move(u)})
	# And the shore they have come to: bare land behind it, as far as one sees.
	var wide_look := look.duplicate()
	wide_look["shadow_m"] = 24.0
	wide_look["blur"] = 0.05
	shot(ASHORE + 14.5, {"look": wide_look, "fov": 46.0, "focus": 2.6, "deep": 0.75, "sway": 0.6, "again": 8.0, "still": 10.0,
		"eye": [[0.0, Vector3(-1.75, 0.40, 1.75)], [9.0, Vector3(-2.05, 0.62, 2.10)], [38.0, Vector3(-2.35, 0.66, 1.70)]], "at": [[0.0, Vector3(0.10, 0.18, 0.25)], [9.0, Vector3(1.0, 0.34, 0.30)], [38.0, Vector3(1.1, 0.36, 0.60)]],
		"step": func(u: float, _d: float) -> void:
			clock.call(u + 15.5)
			_all_grown(low, tall)
			for w in walkers:
				w.move(u + 8.3)})
	words = [[0.8, 5.2, "Cells that stay together, and share the work"], [5.2, 12.6, "Many cells make a body, and the sea fills with ways to be one"], [12.6, ASHORE, "The largest live on the smallest"],
		[ASHORE + 0.4, ASHORE + 6.2, "The first plants to stand on land are no taller than a finger"], [ASHORE + 6.2, INF, "Long after the plants, the first animals follow them out of the water"]]


func _all_grown(low: ShaderMaterial, tall: ShaderMaterial) -> void:
	low.set_shader_parameter("grown", 1.0)
	tall.set_shader_parameter("grown", 1.0)


# The way up the beach, left free.
func _walk(z: float) -> float:
	return 0.05 + 0.10 * sin(z * 2.1 + 0.4)
