# The first tool users, in the land that will be theirs: on a rocky coast by the tide pools, on the bank of
# a stream in the woods, under great trees, out on the open grass, by a fire in the cold, on high ground over
# the morning's cloud, or in the mouth of a cave over a dry land. What they do, the hour and the way they are filmed follow the place
# (LifeCasting); stone meets stone in all of them. Two worlds with the same kind of place still differ: the
# hour, the season in the woods and the side it is filmed from come from the planet's own seed (_one_of).
extends LifeScene

const CUT := 6.8
const WIDE := 13.8

var _people: Array[LifePeople] = []
var _maker: LifePeople
var _chips := []
var _struck := -1
var _rise: Callable
var _day := {}
var _at := {}                  # who -> where they are


func build() -> void:
	var make: String = part["make"]
	opens = {"plain": LifeStage.DUST, "shelter": LifeStage.DUST, "coast": LifeStage.WAVE, "heights": LifeStage.SNOW, "uplands": LifeStage.SMOKE}.get(make, LifeStage.LEAVES)
	closes = LifeStage.LEAVES if opens == LifeStage.WAVE else opens
	if make == "uplands":
		matter = {LifeStage.SMOKE: [Color(0.97, 0.93, 0.90), Color(0.62, 0.66, 0.74)]}      # a cloud goes by
	hear = {"uplands": [0.15, 0.0, 0.0, 0.0], "coast": [0.05, 0.0, 0.30, 0.0], "plain": [0.13, 0.0, 0.0, 0.0], "heights": [0.13, 0.42, 0.0, 0.0], "shelter": [0.03, 0.42, 0.0, 0.0]}.get(make, [0.06, 0.0, 0.0, 0.0])
	match make:
		"coast": _coast()
		"plain": _plain()
		"heights": _heights()
		"uplands": _uplands()
		"shelter": _shelter()
		"warm_river": _under_trees()
		_: _stream()


# --- Those who live there ----------------------------------------------------------------------------------------

# [[who, x, z, turn], ..]: a turn of 0 looks away from the camera's side, along -z.
func _settle(who: Array) -> void:
	var skin := mat("life_skin")
	var stone := mat("life_rock", {"detail_m": 0.35, "film": 0.10})
	for w: Array in who:
		var at := Vector3(w[1], float(_rise.call(w[1], w[2])), w[2])
		var one := LifePeople.new(w[0], LifeStage.figure(w[0]), skin, stone, at, w[3])
		_set.add_child(one.it)
		_people.append(one)
		_at[w[0]] = at
		if w[0] == "maker":
			_maker = one
	# The flakes that fly: each [its node, where from, how fast, for how long (-1: not), its spin, its size].
	for i in 9:
		_chips.append([stand(LifeStage.model("maker", "Flake"), stone, Transform3D(Basis.IDENTITY, Vector3(0, -9, 0))), Vector3.ZERO, Vector3.ZERO, -1.0, Vector3.ZERO, 1.0])
	# What earlier days have left about the maker's feet.
	var old := []
	for i in 46:
		var a := _rng.randf() * TAU
		var r := 0.25 + 0.75 * sqrt(_rng.randf())
		var p := (_at["maker"] as Vector3) + _maker.it.basis * Vector3(cos(a) * r, 0, -0.45 + sin(a) * r * 0.7)
		old.append([Transform3D(Basis.from_euler(Vector3(_rng.randf_range(-0.3, 0.3), _rng.randf() * TAU, _rng.randf_range(-0.3, 0.3))).scaled(Vector3.ONE * _rng.randf_range(0.5, 1.6)), Vector3(p.x, float(_rise.call(p.x, p.z)) + 0.004, p.z)), 0.0])
	strew(LifeStage.model("maker", "Flake"), stone, old, false)


# Whether the ground is left bare for them: where they sit and stand, and before the eye.
func _worn(x: float, z: float, by := 0.75) -> bool:
	for k: String in _at:
		var p: Vector3 = _at[k]
		if Vector2(x - p.x, z - p.z).length() < by:
			return true
	return false


func _live(at: float) -> Callable:
	return func(u: float, d: float) -> void:
		var s := at + u
		for one in _people:
			one.move(s)
		var count := int(LifePeople.lifted(s).y)
		if count != _struck:
			if _struck >= 0 and count == _struck + 1:
				cue = "knap"
				var from := _maker.it.transform * LifePeople.STRUCK
				for k in 3:   # one flake, and two splinters with it
					var c: Array = _chips[(count * 3 + k) % _chips.size()]
					c[1] = from
					c[2] = _maker.it.basis * Vector3(lerpf(-0.75, 0.75, (k + _rng.randf()) / 3.0), _rng.randf_range(0.4, 0.9) * (1.0 + 0.4 * k), -_rng.randf_range(0.5, 1.2))
					c[3] = 0.0
					c[4] = Vector3(_rng.randf_range(-22.0, 22.0), _rng.randf_range(-15.0, 15.0), _rng.randf_range(-9.0, 9.0))
					c[5] = _rng.randf_range(0.8, 1.1) if k == 0 else _rng.randf_range(0.25, 0.5)
			_struck = count
		for c: Array in _chips:
			if c[3] < 0.0:
				continue
			c[3] += d
			var t: float = c[3]
			var p: Vector3 = c[1] + c[2] * t + Vector3.DOWN * 4.9 * t * t
			var floor_y := float(_rise.call(p.x, p.z)) + 0.004
			var lies := Basis.from_euler(c[4] * t if p.y > floor_y else Vector3(0.0, c[4].y, 0.0))
			(c[0] as Node3D).transform = Transform3D(lies.scaled(Vector3.ONE * float(c[5])), Vector3(p.x, maxf(p.y, floor_y), p.z))
			if p.y <= floor_y:
				c[3] = -1.0


# --- How they are filmed --------------------------------------------------------------------------------------------

func _look(with := {}) -> Dictionary:
	var out := {"sky": _day["sky"], "sun": _day["sun"], "sky_light": 1.55, "fill": 0.22, "ssao": 0.25, "shadow_m": 40.0, "blur": 0.10, "glow": 0.35}
	out.merge(with, true)
	return out


# Whether a tree there would stand between them and the sun.
func _shades(x: float, z: float) -> bool:
	var to: Vector3 = _day["sun"][0]
	var way := Vector2(to.x, to.z).normalized()
	var along := Vector2(x, z).dot(way)
	return along > -1.0 and absf(Vector2(x, z).dot(way.orthogonal())) < 5.5 and along < 15.0 / maxf(to.y, 0.12)


# The hands and the stone, and the face that looks at the edge between the blows. `side`: from the maker's
# right (1) or left (-1).
func _hands(from: float, side: float, with := {}) -> void:
	var hit := _maker.it.transform * LifePeople.STRUCK
	var b := _maker.it.basis
	var beat := fmod(from, LifePeople.BEAT)
	var looks := 2.75 - beat if beat < 2.4 else LifePeople.BEAT + 2.75 - beat
	var near := hit + b * Vector3(0.30 * side, 0.16, -0.60)
	var back := hit + b * Vector3(0.36 * side, 0.20, -1.02)
	var face := hit + Vector3(0, 0.27, 0)
	shot(from, {"look": _look({"blur": 0.12, "near": 0.03, "shadow_m": 14.0}.merged(with, true)), "fov": 27.0, "focus": [[0.0, 0.68], [looks, 0.72], [looks + 1.2, 1.12], [looks + 2.6, 1.12], [looks + 4.0, 0.9]], "deep": 0.22, "sway": 1.4,
		"eye": [[0.0, near], [looks, near.lerp(back, 0.15)], [looks + 1.2, back], [looks + 2.6, back], [looks + 4.0, near.lerp(back, 0.5)]],
		"at": [[0.0, hit + Vector3(0, 0.015, 0)], [looks, hit + Vector3(0, 0.03, 0)], [looks + 1.2, face], [looks + 2.6, face], [looks + 4.0, hit + Vector3(0, 0.05, 0)]], "step": _live(from)})


# The young one's face, over the maker's work.
func _learns(from: float, with := {}) -> void:
	var face: Vector3 = _at["learner"] + Vector3.UP * 0.80
	var hit := _maker.it.transform * LifePeople.STRUCK
	var mid := face.lerp(hit, 0.42)
	var b := _maker.it.basis
	var away := (b * Vector3(-0.15, 0.0, -1.0)).normalized()
	shot(from, {"look": _look({"blur": 0.11, "near": 0.03, "shadow_m": 18.0}.merged(with, true)), "fov": 30.0, "focus": 1.75, "deep": 0.26, "sway": 1.1,
		"eye": [[0.0, mid + away * 1.95 + Vector3(0.35, 0.32, 0.0)], [7.2, mid + away * 1.62 + Vector3(-0.10, 0.20, 0.0)]], "at": [[0.0, mid + Vector3(0, 0.03, 0)], [7.2, mid.lerp(face, 0.3) + Vector3(0, 0.02, 0)]], "step": _live(from)})


# The one with the stick, and what lies at the end of it.
func _tends(from: float, side: float, with := {}) -> void:
	var g: LifePeople = _people.filter(func(p): return p.who == "gatherer")[0]
	var tip := g.it.transform * Vector3(0.05, 0.10, -0.92)
	var mid := g.it.transform * Vector3(0.03, 0.58, -0.42)
	shot(from, {"look": _look({"blur": 0.11, "near": 0.03, "shadow_m": 18.0}.merged(with, true)), "fov": 34.0, "focus": [[0.0, 1.35], [7.2, 1.9]], "deep": 0.30, "sway": 1.0,
		"eye": [[0.0, tip + g.it.basis * Vector3(1.15 * side, 0.42, -0.62)], [7.2, mid + g.it.basis * Vector3(1.50 * side, 0.38, -1.15)]], "at": [[0.0, tip.lerp(mid, 0.25)], [7.2, mid + Vector3(0, 0.10, 0)]], "step": _live(from)})


func _wide(from: float, plan: Dictionary) -> void:
	plan.merge({"sway": 0.6, "step": _live(from)})
	plan["look"] = _look(plan.get("look", {}))
	shot(from, plan)


# --- What they have ----------------------------------------------------------------------------------------------

# Wood, laid from one point to another and not quite straight.
func _pole(a: Vector3, b: Vector3, thick: float, m: Material) -> void:
	var path := PackedVector3Array()
	var side := (b - a).cross(Vector3(0.3, 1.0, 0.2)).normalized() * a.distance_to(b)
	var bow := _rng.randf_range(-0.035, 0.035)
	for i in 14:
		var u := i / 13.0
		path.append(a.lerp(b, u) + side * (bow * sin(u * PI) + 0.006 * sin(u * 17.0)))
	stand(tube(path, func(u: float) -> float: return thick * (1.1 - 0.45 * u) * (1.0 + 0.10 * sin(u * 23.0)), 8), m, Transform3D.IDENTITY)


func _wood(dark := 1.0) -> ShaderMaterial:
	return mat("life_rock", {"detail_m": 0.12, "tint": Color(0.30, 0.215, 0.145) * dark})


# A fire in a ring of stones, with the light it throws.
func _fire(at: Vector3, big := 1.0) -> void:
	var char_wood := _wood(0.34)
	for i in 9:
		var a := TAU * i / 9.0 + _rng.randf() * 0.4
		var out := Vector3(cos(a), 0, sin(a))
		_pole(at + out * 0.30 * big + Vector3(0, 0.015, 0), at + out * -0.05 * big + Vector3(0, _rng.randf_range(0.16, 0.30) * big, 0), 0.026 * big, char_wood)
	for i in 11:
		var a := TAU * i / 11.0
		stand(LifeStage.model("pioneers", ["Rock_A", "Rock_B", "Rock_C"][i % 3]), mat("life_rock", {"detail_m": 0.25, "tint": Color(0.50, 0.46, 0.43)}) if i == 0 else _mats[-1],
			spot(at.x + cos(a) * 0.46 * big, at.z + sin(a) * 0.46 * big, at.y - 0.03, 0.095 * _rng.randf_range(0.8, 1.35), 0.4))
	var sheet_of := QuadMesh.new()
	sheet_of.size = Vector2(0.62, 0.98)
	sheet_of.center_offset = Vector3(0, 0.49, 0)
	var flame := mat("life_fire")
	for f in [[0.0, 0.0, 1.0], [0.10, 0.07, 0.72], [-0.11, 0.04, 0.80], [0.02, -0.10, 0.66]]:
		stand(sheet_of, flame, Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * big * float(f[2])), at + Vector3(f[0], 0.02, f[1]) * big), null, false).set_instance_shader_parameter("own", _rng.randf())
	drift(8, 90, {"room": Vector3(0.7, 2.6, 0.7) * big, "middle": at + Vector3.UP * 0.25, "large": 0.010, "colour": Color(1.0, 0.42, 0.10)})
	drift(3, 70, {"room": Vector3(0.9, 4.6, 0.9), "middle": at + Vector3.UP * 0.75 * big, "large": 0.32, "colour": Color(0.30, 0.29, 0.29) * 0.6, "share": 0.55})
	var glow := OmniLight3D.new()
	glow.light_color = Color(1.0, 0.60, 0.31)
	glow.omni_range = 9.0
	glow.omni_attenuation = 1.3
	glow.shadow_enabled = true
	glow.shadow_bias = 0.04
	glow.light_size = 0.12
	glow.position = at + Vector3.UP * 0.55 * big
	_set.add_child(glow)
	_hearth = glow
	_hearth_at = glow.position


var _hearth: OmniLight3D
var _hearth_at := Vector3.ZERO


# A fire's light breathes; it does not flash.
func _burns(energy: float, then: Callable) -> Callable:
	return func(u: float, d: float) -> void:
		var t := u * 1.0
		_hearth.light_energy = energy * (1.0 + 0.09 * sin(t * 5.3) + 0.06 * sin(t * 8.9 + 1.0) + 0.05 * sin(t * 2.1))
		_hearth.position = _hearth_at + Vector3(0.025 * sin(t * 4.1), 0.03 * sin(t * 6.2), 0.02 * cos(t * 4.7))
		then.call(u, d)


# A hide hung between four corners, sagging.
func _hide(a: Vector3, b: Vector3, c: Vector3, d: Vector3, sag: float, tone: Color) -> void:
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var col := PackedColorArray()
	var uv := PackedVector2Array()
	var uv2 := PackedVector2Array()
	var idx := PackedInt32Array()
	var n := 26
	for j in n + 1:
		for i in n + 1:
			var u := float(i) / n
			var v := float(j) / n
			var ragged := 0.035 * noise(u * 9.0 + a.x * 7.0, v * 9.0)
			var p := a.lerp(b, u + ragged * v).lerp(d.lerp(c, u + ragged * v), v + ragged)
			p.y -= sag * sin(PI * v) * (0.5 + 0.5 * sin(PI * u)) - 0.03 * noise(u * 5.0, v * 5.0 + a.z)
			pts.append(p)
			var shade := 0.75 + 0.35 * noise(u * 3.0 + 9.0, v * 3.0)
			col.append(Color(sqrt(tone.r * shade), sqrt(tone.g * shade), sqrt(tone.b * shade), 0.5))
			uv.append(Vector2(v * 1.4, u * 1.4))
			uv2.append(Vector2(u * 0.9 + a.x, 1.0))
	for j in n + 1:
		for i in n + 1:
			var k := j * (n + 1) + i
			var e := pts[j * (n + 1) + mini(i + 1, n)] - pts[j * (n + 1) + maxi(i - 1, 0)]
			var f := pts[mini(j + 1, n) * (n + 1) + i] - pts[maxi(j - 1, 0) * (n + 1) + i]
			nrm.append(f.cross(e).normalized())
			if i < n and j < n:
				idx.append_array([k, k + 1, k + n + 1, k + 1, k + n + 2, k + n + 1, k, k + n + 1, k + 1, k + 1, k + n + 1, k + n + 2])
	stand(_mesh(pts, nrm, idx, col, uv, uv2), mat("life_skin"), Transform3D.IDENTITY)


func _shells(at: Vector3, count: int, wide: float) -> void:
	var half := SphereMesh.new()
	half.radius = 1.0
	half.height = 1.0
	half.is_hemisphere = true
	half.radial_segments = 14
	half.rings = 5
	var spots := [[], []]
	for i in count:
		var a := _rng.randf() * TAU
		var r := sqrt(_rng.randf())
		var p := at + Vector3(cos(a), 0, sin(a)) * r * wide
		p.y = float(_rise.call(p.x, p.z)) + 0.13 * wide * (1.0 - r * r) * _rng.randf()
		var big := _rng.randf_range(0.022, 0.046)
		spots[i % 2].append([Transform3D(Basis.from_euler(Vector3(_rng.randf_range(-0.7, 0.7) + (PI if i % 3 == 0 else 0.0), _rng.randf() * TAU, _rng.randf_range(-0.7, 0.7))).scaled(Vector3(big, big * 0.42, big * 1.35)), p + Vector3.UP * 0.008), 0.0])
	strew(half, mat("life_rock", {"detail_m": 0.06, "tint": Color(0.82, 0.76, 0.68)}), spots[0])
	strew(half, mat("life_rock", {"detail_m": 0.05, "tint": Color(0.17, 0.19, 0.25)}), spots[1])


# --- The places ------------------------------------------------------------------------------------------------------

# The edge of the sea at low water. One prises shells from the rock; stone is what opens them.
func _coast() -> void:
	var here := stage_set()
	facing = float(world["coast_at"])
	_day = LifeCasting.air(world, 98.0, 25.0, 0.0, {"air": {"mist": 0.0018, "mist_high": 3.0}, "sky": {"cover": 0.34}})
	var edge := 6.2
	_rise = func(x: float, z: float) -> float:
		var y := 0.085 * (z + edge) + 0.05 * noise(x * 0.8, z * 0.8) + 0.16 * noise(x * 0.21 + 4.0, z * 0.21) * smoothstep(1.6, 5.0, Vector2(x, z).length())
		return y + 0.10 * maxf(absf(x) - 7.0, 0.0) * smoothstep(-7.0, 2.0, z) + 0.5 * smoothstep(3.0, 12.0, z)
	_settle([["maker", -0.95, 0.35, PI - 0.50], ["learner", -1.98, 0.30, PI + 0.95], ["gatherer", 1.35, -1.55, 0.55], ["pointer", 3.3, -0.8, -0.25]])
	var lie := height_map(_rise, 60.0, 512, Vector2(0, -20.0))
	lie.merge({"level": 0.0, "wash_high": 0.13, "wash_s": 7.0, "wash_edge": edge, "swell": 0.30, "swell_m": 6.5})
	var sand: Array = LifeCasting.sand(world) if float(world["temp_c"]) > 12.0 else GRAVEL
	sheet(_rise, ground_mat(sand, [4, Color(0.42, 0.39, 0.36)], {"mixed": 0.46, "tile_m": 1.6, "patch_m": 1.4, "washed": true}), 110.0, 230, Vector2(0, -2), 2.0)
	var deep := LifeCasting.sea(world)
	var blue: Color = deep["water"]
	sheet(func(_x, _z): return 0.0, mat("life_water", {"shallow": blue.lerp(Color(0.55, 0.62, 0.52), 0.40), "deep_water": blue.darkened(0.45), "clear_m": 0.9, "wave_m": 0.9, "chop": 0.9}), 1400.0, 320, Vector2(0, -12.0), 3.8)
	far_land(_day["air"], {"near": 60.0, "base": 0.0, "steepest": 11.0, "sea_ahead": 2600.0})
	var wet := mat("life_rock", {"detail_m": 0.30, "film": 0.42, "film_colour": Color(0.16, 0.19, 0.08), "film_other": Color(0.36, 0.33, 0.27), "tint": Color(0.86, 0.84, 0.82), "wet": 0.6})
	var high_rock := mat("life_rock", {"detail_m": 0.40, "film": 0.28, "film_colour": Color(0.36, 0.33, 0.20), "film_other": Color(0.45, 0.30, 0.10)})
	rocks(60, wet, _rise, 0.10, 0.75, func(i):
		var p := Vector2(_rng.randf_range(-9, 9), _rng.randf_range(-8.5, -2.6))
		return p if absf(p.x + 0.4) > 0.9 else p + Vector2(2.4 * (1 if i % 2 else -1), 0))
	for r in [[1.02, -2.55, 0.30, "Rock_A"], [1.55, -2.80, 0.24, "Rock_C"], [0.62, -2.38, 0.16, "Rock_B"], [2.05, -2.45, 0.20, "Rock_B"], [1.22, -2.25, 0.09, "Rock_C"]]:
		stand(LifeStage.model("pioneers", r[3]), wet, spot(r[0], r[1], float(_rise.call(r[0], r[1])) - 0.25 * r[2], r[2], 0.3))
	for r in [[-5.4, -3.4, 2.1, "Rock_A"], [-7.6, -5.4, 2.9, "Rock_C"], [7.4, -5.0, 2.4, "Rock_B"], [9.8, -8.0, 3.4, "Rock_A"], [-11.0, -9.5, 3.8, "Rock_B"], [-3.9, -1.0, 0.5, "Rock_B"], [4.6, 0.9, 0.7, "Rock_C"]]:
		stand(LifeStage.model("pioneers", r[3]), high_rock, spot(r[0], r[1], float(_rise.call(r[0], r[1])) - 0.35 * r[2], r[2], 0.25))
	_shells(_at["maker"] + Vector3(0.55, 0, 0.95), 170, 0.42)
	_shells(_at["maker"] + Vector3(0.95, 0, -0.25), 60, 0.30)
	var drifted := _wood(1.5)
	_pole(Vector3(-4.2, _rise.call(-4.2, 0.6) + 0.10, 0.6), Vector3(-2.7, _rise.call(-2.7, -1.5) + 0.12, -1.5), 0.10, drifted)
	_pole(Vector3(2.5, _rise.call(2.5, 0.9) + 0.05, 0.9), Vector3(4.4, _rise.call(4.4, 0.3) + 0.09, 0.3), 0.06, drifted)
	tell(here, _day["air"])
	tell(here, lie)
	var clock := func(then: Callable, from: float) -> Callable:
		return func(u: float, d: float) -> void:
			tell(here, {"wash_clock": from + u})
			then.call(u, d)
	_tends(0.0, 1.0)
	_hands(CUT, 1.0)
	_wide(WIDE, {"fov": [[0.0, 44.0], [10.0, 50.0]], "focus": 5.0, "deep": 0.8, "eye": [[0.0, Vector3(-2.7, 1.25, 2.9)], [11.0, Vector3(0.1, 1.75, 4.0)]], "at": [[0.0, Vector3(0.0, 1.00, -1.6)], [11.0, Vector3(0.7, 1.20, -5.0)]]})
	for s in shots:
		s["step"] = clock.call(s["step"], float(s["from"]))
	words = [[0.8, CUT, "The tide goes out, and leaves a table laid"], [CUT, WIDE, "They break stone to make an edge, and an edge opens anything"], [WIDE, INF, "They teach it. This shore will be the first to have a name"]]


# The bank of a stream in the woods: in the morning, late in the day, or under cloud; in autumn where there is one.
func _stream() -> void:
	var here := stage_set()
	facing = float(world["river_at"]) if float(world["river_km"]) < 60.0 else float(world["climb_at"])
	var hour := _one_of(3, 1)
	match hour:
		0: _day = LifeCasting.air(world, 104.0, 27.0, 0.0, {"air": {"mist": 0.006, "mist_high": 2.0, "haze_km": 16.0}})
		1: _day = LifeCasting.air(world, 122.0, 13.0, 0.0, {"air": {"mist": 0.0030, "mist_high": 2.0, "haze_km": 18.0}, "sky": {"cover": 0.24, "high_cover": 0.60}})
		_: _day = LifeCasting.air(world, 132.0, 48.0, 0.0, {"air": {"mist": 0.012, "mist_high": 3.4, "haze_km": 9.0}, "sky": {"cover": 0.74, "high_cover": 0.70}})
	var autumn := 0.62 if float(world["temp_c"]) < 15.0 and absf(float(world["lat"])) > 24.0 and _one_of(2, 2) == 1 else 0.0
	var leaf := leaf_mat({"autumn": autumn, "turned": Color(0.60, 0.36, 0.10)})
	_evergreen = leaf_mat() if autumn > 0.0 else null
	var course := func(x: float) -> float: return -4.7 - 0.9 * sin(x * 0.24 + 0.5) - 0.10 * x
	_rise = func(x: float, z: float) -> float:
		var far := z - float(course.call(x))
		var y := 0.10 * noise(x * 0.25, z * 0.25) * smoothstep(0.8, 3.0, Vector2(x + 0.5, z).length()) + 0.02 * noise(x * 1.6, z * 1.6)
		y -= 0.62 * (1.0 - smoothstep(0.55, 1.75, absf(far)))
		return y + 0.035 * maxf(-far - 3.0, 0.0) + 0.0022 * pow(maxf(-far - 6.0, 0.0), 2.0)
	_settle([["maker", -0.66, 0.0, PI - 0.42], ["learner", -1.66, 0.02, PI + 1.08], ["gatherer", 1.75, -1.75, 0.30], ["watcher", 3.4, -1.7, 0.35]])
	sheet(_rise, ground_mat(LITTER if autumn > 0.0 else TURF, SOIL if autumn == 0.0 else TURF, {"mixed": 0.54, "tile_m": 1.5, "patch_m": 1.1, "wet_below": -0.22}), 120.0, 210, Vector2(0, -8), 1.9)
	var lie := height_map(_rise, 50.0, 512, Vector2(0, -6.0))
	lie.merge({"level": -0.26, "wash_high": 0.0})
	sheet(func(_x, _z): return 0.0, mat("life_water", {"shallow": Color(0.22, 0.25, 0.16), "deep_water": Color(0.045, 0.085, 0.075), "clear_m": 0.45, "wave_m": 0.35, "chop": 0.7, "flows": Vector2(0.55, 0.05), "foam": 0.0,
		"bank": 0.20, "bank_colour": LifeScene.greens(world) * Color(0.62, 0.52, 0.42)}), 50.0, 40, Vector2(0, -6))
	tell(here, lie)
	far_land(_day["air"], {"near": 50.0, "steepest": 13.0})
	var clear := func(x: float, z: float) -> bool: return absf(z - float(course.call(x))) > 2.4 and absf(x - 1.0 - 0.10 * z) > 3.2 and not _shades(x, z)
	trees(scatter(46, 8.0, 26.0, PI, 0.0, clear), leaf, _rise, "LOD0", 0.95)
	trees(scatter(60, 26.0, 64.0, 1.0, 0.0, func(x, z): return absf(x - 1.0 + 0.05 * z) > 5.0 and not _shades(x, z)), leaf, _rise, "LOD0", 0.95)
	var open := func(x: float, z: float) -> bool: return not _worn(x, z) and absf(z - float(course.call(x))) > 1.1 and not (absf(x) < 1.0 and z > 0.6)
	grass(520, _rise, {"dried": 0.25 + 0.6 * autumn}, 16.0, 0.62, -0.05, open, 0.85)
	var ferns := []
	for i in 400:
		var p := Vector2(_rng.randf_range(-9, 9), _rng.randf_range(-12.0, 1.5))
		if ferns.size() < 90 and open.call(p.x, p.y) and Vector2(p.x, p.y).length() > 2.4 and noise(p.x * 0.5 + 20.0, p.y * 0.5) > 0.0:
			ferns.append([spot(p.x, p.y, _rise.call(p.x, p.y), _rng.randf_range(0.8, 1.5)), _rng.randf()])
	strew(LifeStage.model("pioneers", "Fern_A"), mat("life_plant", {"size": 0.46, "wind": 0.8}), ferns)
	var moss := mat("life_rock", {"detail_m": 0.35, "film": 0.55, "film_colour": Color(0.17, 0.24, 0.08), "film_other": Color(0.30, 0.31, 0.16)})
	rocks(40, moss, _rise, 0.08, 0.5, func(_i):
		var x := _rng.randf_range(-9, 10)
		return Vector2(x, float(course.call(x)) + _rng.randf_range(-1.7, 1.7)))
	for r in [[-2.95, -0.95, 0.62, "Rock_A"], [-3.9, -2.0, 0.9, "Rock_B"], [0.35, 0.62, 0.075, "Rock_A"], [4.9, -1.0, 0.7, "Rock_C"]]:
		stand(LifeStage.model("pioneers", r[3]), moss, spot(r[0], r[1], float(_rise.call(r[0], r[1])) - 0.25 * r[2], r[2], 0.2))
	# A tree that came down across the water.
	_pole(Vector3(-6.4, 0.45, -2.4), Vector3(-1.4, 0.28, -7.6), 0.24, mat("life_rock", {"detail_m": 0.30, "tint": Color(0.74, 0.60, 0.45), "film": 0.45, "film_colour": Color(0.17, 0.24, 0.08), "film_other": Color(0.26, 0.27, 0.12)}))
	drift(4, 50, {"room": Vector3(8, 1.2, 6), "middle": Vector3(0, 0.15, -2.0), "large": 0.0030, "colour": Color(1.0, 0.90, 0.68)})
	drift(7, 22, {"room": Vector3(26, 0.5, 9), "middle": Vector3(0, -0.2, -6.5), "large": 1.9, "colour": _day["air"]["haze"], "lit": Color(1.0, 0.94, 0.84), "wind": Vector2(0.18, 0.0), "dense": 0.13})
	tell(here, _day["air"])
	var wood := {"sky_light": [1.85, 1.90, 2.10][hour], "fill": [0.22, 0.22, 0.10][hour]}
	_hands(0.0, 1.0, wood)
	_learns(CUT, wood)
	_wide(WIDE, {"look": wood, "fov": [[0.0, 42.0], [10.0, 48.0]], "focus": 5.2, "deep": 0.8, "eye": [[0.0, Vector3(-2.5, 1.00, 2.9)], [11.0, Vector3(0.1, 1.55, 3.9)]], "at": [[0.0, Vector3(0.0, 0.88, -1.2)], [11.0, Vector3(0.8, 1.15, -5.0)]]})
	words = [[0.8, CUT, "They break stone to make an edge"], [CUT, WIDE, "And teach it"], [WIDE, INF, "Water, wood and stone within a day's walk: they have no need to go on"]]


# Under great trees by a broad warm river: roots dug, fruit laid by, and light that comes down in pieces, or in
# long bars at the end of the day.
func _under_trees() -> void:
	var here := stage_set()
	facing = float(world["river_at"]) if float(world["river_km"]) < 60.0 else float(world["climb_at"])
	var late := _one_of(2, 1) == 1
	_day = LifeCasting.air(world, -38.0 if late else -64.0, 14.0 if late else 43.0, 0.0, {"air": {"mist": 0.007, "mist_high": 5.0, "haze_km": 13.0}, "sky": {"cover": 0.30 if late else 0.44}})
	_rise = func(x: float, z: float) -> float:
		var y := 0.09 * noise(x * 0.3, z * 0.3) * smoothstep(0.8, 3.0, Vector2(x - 0.6, z).length()) + 0.02 * noise(x * 1.7, z * 1.7)
		return y - 0.85 * smoothstep(-5.4, -8.2, z + 0.7 * sin(x * 0.2)) + 1.5 * smoothstep(-27.0, -34.0, z) + 0.014 * maxf(-z - 34.0, 0.0)
	_settle([["maker", 0.75, 0.0, PI + 0.40], ["learner", 1.76, 0.10, PI - 1.02], ["gatherer", -1.55, -0.55, -0.75], ["pointer", -3.2, -2.7, 0.15], ["watcher", -4.15, -2.5, -0.45]])
	sheet(_rise, ground_mat([8, Color(0.36, 0.27, 0.15)], TURF, {"mixed": 0.46, "tile_m": 1.6, "patch_m": 1.6, "wet_below": -0.36}), 130.0, 200, Vector2(0, -14), 1.8)
	var lie := height_map(_rise, 90.0, 512, Vector2(0, -18.0))
	lie.merge({"level": -0.42, "wash_high": 0.0})
	sheet(func(_x, _z): return 0.0, mat("life_water", {"shallow": Color(0.34, 0.28, 0.14), "deep_water": Color(0.17, 0.145, 0.075), "clear_m": 0.35, "wave_m": 0.8, "chop": 0.35, "flows": Vector2(-0.5, 0.0), "foam": 0.0,
		"bank": 0.22, "bank_colour": LifeScene.greens(world) * Color(0.60, 0.55, 0.40)}), 90.0, 40, Vector2(0, -18))
	tell(here, lie)
	far_land(_day["air"], {"near": 70.0, "steepest": 9.0})
	var clear := func(x: float, z: float) -> bool: return z > -5.0 and (absf(x) > 5.2 or z > 7.0) and not _worn(x, z, 2.2) and not _shades(x, z)
	trees(scatter(26, 5.5, 15.0, PI, 0.0, clear), leaf_mat(), _rise, "LOD0", 1.3)
	trees(scatter(40, 16.0, 46.0, PI, 0.0, func(x, z): return z > -4.0 and not _shades(x, z)), leaf_mat(), _rise, "LOD0", 1.2)
	trees(scatter(80, 32.0, 60.0, 1.0, 0.0), leaf_mat(), _rise, "LOD0", 1.25)
	var open := func(x: float, z: float) -> bool: return z > -6.6 and not _worn(x, z) and not (absf(x) < 1.1 and z > 0.6)
	grass(240, _rise, {"dried": 0.05, "wind": 0.6}, 9.0, 0.7, 0.0, func(x, z): return open.call(x, z) and not _worn(x, z, 1.7), 0.8)
	var ferns := []
	for i in 700:
		var p := Vector2(_rng.randf_range(-10, 10), _rng.randf_range(-6.4, 2.0))
		if ferns.size() < 130 and open.call(p.x, p.y) and p.length() > 2.6 and noise(p.x * 0.45 + 20.0, p.y * 0.45) > -0.05:
			ferns.append([spot(p.x, p.y, _rise.call(p.x, p.y), _rng.randf_range(0.9, 1.7)), _rng.randf()])
	strew(LifeStage.model("pioneers", "Fern_A"), mat("life_plant", {"size": 0.46, "wind": 0.6, "tint": Color(0.86, 0.92, 0.66)}), ferns)
	rocks(12, mat("life_rock", {"detail_m": 0.35, "film": 0.6, "film_colour": Color(0.14, 0.22, 0.07), "film_other": Color(0.26, 0.28, 0.13)}), _rise, 0.1, 0.5, func(i): return Vector2(_rng.randf_range(2.4, 8.0) * (1 if i % 2 else -1), _rng.randf_range(-6.0, 0.5)))
	# Roots out of the ground, and fruit.
	var earth := _wood(1.25)
	var tip: Vector3 = _at["gatherer"] + (_people[2].it.basis * Vector3(0.05, 0, -0.94))
	for i in 16:
		var a := _rng.randf() * TAU
		var p := tip + Vector3(0.42, 0.0, 0.12) + Vector3(cos(a), 0, sin(a)) * 0.20 * _rng.randf()
		p.y = float(_rise.call(p.x, p.z)) + 0.03 + 0.06 * _rng.randf()
		var b := p + Vector3(_rng.randf_range(-0.12, 0.12), _rng.randf_range(-0.01, 0.02), _rng.randf_range(-0.12, 0.12))
		stand(tube(PackedVector3Array([p, p.lerp(b, 0.35) + Vector3.UP * 0.01, p.lerp(b, 0.7), b]), func(u: float) -> float: return 0.026 * sin(PI * clampf(0.12 + 0.80 * u, 0.0, 1.0)), 8), earth, Transform3D.IDENTITY)
	var ball := SphereMesh.new()
	ball.radius = 1.0
	ball.height = 2.0
	ball.radial_segments = 16
	ball.rings = 8
	var fruit := []
	for i in 26:
		var a := _rng.randf() * TAU
		var r := 0.17 * sqrt(_rng.randf())
		var p: Vector3 = _at["learner"] + Vector3(0.62 + cos(a) * r, 0, -0.10 + sin(a) * r)
		fruit.append([Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * _rng.randf_range(0.024, 0.036)), Vector3(p.x, float(_rise.call(p.x, p.z)) + 0.03 + 0.05 * _rng.randf(), p.z)), 0.0])
	strew(ball, mat("life_rock", {"detail_m": 0.4, "tint": Color(0.62, 0.21, 0.06)}), fruit)
	drift(4, 90, {"room": Vector3(9, 2.2, 7), "middle": Vector3(0, 0.2, -2.0), "large": 0.0034, "colour": Color(1.0, 0.92, 0.66)})
	drift(7, 16, {"room": Vector3(40, 1.2, 16), "middle": Vector3(0, -0.4, -20), "large": 4.0, "colour": _day["air"]["haze"], "lit": Color(1.0, 0.96, 0.86), "wind": Vector2(-0.2, 0.0), "dense": 0.13})
	tell(here, _day["air"])
	var wood := {"sky_light": 2.5, "fill": 0.45} if late else {"sky_light": 1.9}
	_tends(0.0, -1.0, wood)
	_learns(CUT, wood)
	_wide(WIDE, {"look": wood, "fov": [[0.0, 46.0], [10.0, 52.0]], "focus": 5.0, "deep": 0.8, "eye": [[0.0, Vector3(2.8, 1.20, 3.0)], [11.0, Vector3(0.2, 1.55, 4.0)]], "at": [[0.0, Vector3(-0.4, 0.92, -1.4)], [11.0, Vector3(-1.0, 1.25, -6.0)]]})
	words = [[0.8, CUT, "The forest feeds those who know where to dig"], [CUT, WIDE, "They break stone to make an edge, and teach it"], [WIDE, INF, "Beside a river that never fails, they have no need to go on"]]


# Out on the open grass, late in the day or as it begins, with the herds in sight.
func _plain() -> void:
	var here := stage_set()
	facing = float(world["land_at"])
	var first_light := _one_of(2, 1) == 1
	if not first_light:
		_day = LifeCasting.air(world, -80.0, 13.0, 0.0, {"air": {"mist": 0.0030, "mist_high": 2.5, "haze_km": 22.0}, "sky": {"cover": 0.20, "high_cover": 0.5}})
	else:
		_day = LifeCasting.air(world, 28.0, 7.0, 0.0, {"air": {"mist": 0.0100, "mist_high": 3.2, "haze_km": 8.0}, "sky": {"cover": 0.10, "high_cover": 0.62}})
	_rise = func(x: float, z: float) -> float:
		var y := 0.10 * noise(x * 0.22, z * 0.22) * smoothstep(0.8, 3.0, Vector2(x + 0.5, z).length()) + 0.02 * noise(x * 1.6, z * 1.6)
		return y - 1.5 * smoothstep(3.4, 15.0, -z) + 0.30 * noise(x * 0.05, z * 0.05) * smoothstep(8.0, 30.0, -z)
	_settle([["maker", -0.80, 0.10, PI - 0.55], ["learner", -1.80, 0.02, PI + 0.95], ["pointer", 1.75, -2.2, -0.05], ["watcher", 2.75, -2.05, 0.30]])
	sheet(_rise, ground_mat([1, Color(0.52, 0.43, 0.26)], SOIL, {"mixed": 0.46, "tile_m": 1.6, "patch_m": 1.8}), 170.0, 200, Vector2(0, -24), 2.0)
	far_land(_day["air"], {"near": 90.0, "steepest": 10.0, "parch": 0.45, "meets": _rise})
	var leaf := leaf_mat({"dried": 0.25})
	trees([Vector2(-6.6, -6.5)], leaf, _rise, "LOD0", 1.15)
	trees(scatter(16, 24.0, 90.0, 0.85, 0.0), leaf, _rise, "LOD0", 1.0)
	var open := func(x: float, z: float) -> bool: return not _worn(x, z, 0.85) and not (absf(x) < 1.2 and z > 0.4)
	grass(1500, _rise, {"dried": 0.80, "wind": 1.6}, 44.0, 0.62, -0.10, open, 1.0)
	rocks(9, mat("life_rock", {"detail_m": 0.4, "film": 0.25, "film_colour": Color(0.34, 0.31, 0.19), "film_other": Color(0.42, 0.28, 0.10)}), _rise, 0.25, 1.1, func(i): return Vector2(_rng.randf_range(3.4, 10.0) * (1 if i % 2 else -1), _rng.randf_range(-9.0, -0.8)))
	var coat := mat("life_coat")
	var herd: Array[LifeGrazer] = []
	for i in 16:
		herd.append(beast("grazers", coat, {"x": -11.0 + 2.1 * (i % 8) + _rng.randf_range(-0.8, 0.8), "z": -21.0 - 3.6 * (i / 8) - _rng.randf_range(0.0, 5.0), "way": 11.0 + _rng.randf_range(0.0, 5.0), "size": 0.62 if i % 6 == 3 else _rng.randf_range(0.92, 1.05), "phase": i * 1.37, "young": i % 6 == 3, "horned": i % 3 == 0}))
	drift(4, 60, {"room": Vector3(9, 1.2, 7), "middle": Vector3(0, 0.2, -2.0), "large": 0.0030, "colour": Color(1.0, 0.82, 0.52)})
	tell(here, _day["air"])
	var with_herd := func(then: Callable, from: float) -> Callable:
		return func(u: float, d: float) -> void:
			for g in herd:
				g.move(from + u + 3.0, d, _rise)
			then.call(u, d)
	# First what they look out on, over their shoulders.
	var light := {"sky_light": 2.7, "fill": 0.55} if first_light else {"sky_light": 1.9}
	_wide(0.0, {"look": light, "fov": 30.0, "focus": [[0.0, 3.6], [3.0, 3.6], [6.0, 22.0]], "deep": 0.45, "eye": [[0.0, Vector3(3.6, 1.62, 1.7)], [7.2, Vector3(2.9, 1.70, 1.2)]], "at": [[0.0, Vector3(1.5, 1.25, -5.0)], [7.2, Vector3(0.9, 1.05, -6.0)]]})
	_hands(CUT, 1.0, light)
	_wide(WIDE, {"look": light, "fov": [[0.0, 38.0], [10.0, 46.0]], "focus": 5.4, "deep": 0.8, "eye": [[0.0, Vector3(-2.6, 0.95, 2.8)], [11.0, Vector3(-0.4, 1.50, 3.9)]], "at": [[0.0, Vector3(-0.5, 0.85, -1.2)], [11.0, Vector3(0.6, 1.10, -6.0)]]})
	for s in shots:
		s["step"] = with_herd.call(s["step"], float(s["from"]))
	words = [[0.8, CUT, "On open ground, the one who sees first eats first"], [CUT, WIDE, "They break stone to make an edge, and teach it"], [WIDE, INF, "The herds come back here every year. So do they, and then they stay"]]


# In the high cold, as the light goes: a fire, a windbreak of hides, and the snow above.
func _heights() -> void:
	var here := stage_set()
	facing = float(world["climb_at"])
	_day = LifeCasting.air(world, 34.0, 1.6, 0.0, {"air": {"mist": 0.0035, "mist_high": 3.0, "haze_km": 7.0}, "sky": {"cover": 0.30, "high_cover": 0.55, "zenith": Color(0.075, 0.125, 0.25), "horizon": Color(0.52, 0.42, 0.44)}})
	_rise = func(x: float, z: float) -> float:
		var y := 0.12 * noise(x * 0.22, z * 0.22) * smoothstep(1.4, 4.0, Vector2(x, z).length()) + 0.025 * noise(x * 1.6, z * 1.6)
		return y - 2.6 * smoothstep(4.6, 26.0, -z) + 0.45 * smoothstep(3.0, 9.0, absf(x)) * smoothstep(-9.0, 0.0, z)
	var fire := Vector3(0.15, 0.0, -0.75)
	_settle([["maker", -1.15, -0.25, PI + 1.80 - TAU], ["learner", -0.85, -1.75, PI + 0.70 + PI], ["gatherer", 1.10, -0.30, 1.12], ["watcher", 3.3, -2.4, 0.15]])
	fire.y = _rise.call(fire.x, fire.z)
	sheet(_rise, ground_mat([0, Color(0.27, 0.27, 0.16)], GRAVEL, {"mixed": 0.54, "tile_m": 1.6, "patch_m": 1.6, "snow": 0.34}), 130.0, 190, Vector2(0, -14), 1.9)
	far_land(_day["air"], {"near": 56.0, "whiten": 0.80, "steepest": 17.0, "ridge": 0.035, "meets": _rise})
	var leaf := leaf_mat({"snow": 0.42, "gust": 0.8})
	trees(scatter(40, 11.0, 48.0, 1.15, 0.0, func(x, z): return absf(x - 1.0) > 5.0), leaf, _rise, "LOD0", 0.85)
	grass(340, _rise, {"dried": 0.75, "snow": 0.18, "wind": 1.3}, 16.0, 0.62, 0.02, func(x, z): return not _worn(x, z) and Vector2(x - fire.x, z - fire.z).length() > 1.0 and not (absf(x) < 1.0 and z > 1.0), 0.75)
	rocks(24, mat("life_rock", {"detail_m": 0.4, "film": 0.35, "film_colour": Color(0.30, 0.30, 0.20), "film_other": Color(0.36, 0.26, 0.12), "snow": 0.40}), _rise, 0.15, 1.3, func(i): return Vector2(_rng.randf_range(3.6, 10.0) * (1 if i % 2 else -1), _rng.randf_range(-9.0, 1.0)))
	_fire(fire, 1.0)
	# The windbreak, open toward the fire.
	var poles := _wood()
	var foot_a := Vector3(-3.35, _rise.call(-3.35, -3.1), -3.1)
	var foot_b := Vector3(-1.10, _rise.call(-1.10, -3.9), -3.9)
	var top_a := Vector3(-2.75, 1.52, -1.95)
	var top_b := Vector3(-0.55, 1.58, -2.75)
	for k in 5:
		_pole(foot_a.lerp(foot_b, k / 4.0), top_a.lerp(top_b, k / 4.0) + (top_a - foot_a).normalized() * _rng.randf_range(0.12, 0.34), 0.026, poles)
	_pole(top_a + Vector3(-0.25, 0, 0.09), top_b + Vector3(0.28, 0, -0.10), 0.030, poles)
	for t in [top_a, top_b]:
		_pole(Vector3(t.x, _rise.call(t.x, t.z), t.z) + Vector3(0.05, 0, 0.12), t + Vector3(0, 0.10, 0), 0.032, poles)
	var across := (foot_b - foot_a) * 0.53
	_hide(top_a + Vector3(-0.12, 0.03, 0), top_a + across + Vector3(0, 0.03, 0), foot_a + across + Vector3(0, 0.05, 0), foot_a + Vector3(-0.12, 0.05, 0), 0.10, Color(0.20, 0.120, 0.065))
	_hide(top_b - across * 1.0 + Vector3(0, 0.05, 0.02), top_b + Vector3(0.12, 0.04, 0.02), foot_b + Vector3(0.12, 0.05, 0.02), foot_b - across * 1.0 + Vector3(0, 0.06, 0.02), 0.12, Color(0.27, 0.175, 0.105))
	# Wood laid by for the night.
	for i in 14:
		var y := 0.04 + 0.055 * (i / 5)
		var o := (i % 5) * 0.075
		_pole(Vector3(1.75 + o, float(_rise.call(1.8, -1.7)) + y, -2.15), Vector3(1.85 + o + _rng.randf_range(-0.05, 0.05), float(_rise.call(1.8, -1.7)) + y, -1.25), 0.028, poles)
	drift(6, 240, {"room": Vector3(20, 5.0, 16), "middle": Vector3(0, 0, -4), "large": 0.010, "colour": Color(0.80, 0.86, 1.0), "wind": Vector2(0.8, 0.3)})
	tell(here, _day["air"])
	var dusk := {"sky_light": 1.25, "fill": 0.0, "exposure": 1.12, "glow": 0.55}
	_tends(0.0, -1.0, dusk)
	_hands(CUT, -1.0, dusk)
	_wide(WIDE, {"look": dusk, "fov": [[0.0, 38.0], [10.0, 46.0]], "focus": 5.0, "deep": 0.8, "eye": [[0.0, Vector3(0.5, 1.00, 2.6)], [11.0, Vector3(1.2, 1.70, 4.2)]], "at": [[0.0, Vector3(-0.25, 0.80, -1.2)], [11.0, Vector3(0.2, 1.50, -5.0)]]})
	for s in shots:
		s["step"] = _burns(1.5, s["step"])
	words = [[0.8, CUT, "They have learned to keep a fire, and the cold stands off"], [CUT, WIDE, "By its light they break stone to make an edge, and teach it"], [WIDE, INF, "Where others would go down to the warm, they stay"]]


# On a stony brow at sunrise, with the valleys below still under cloud: stones set on one another to find the
# way back by, and one who shows the rest what lies out there.
func _uplands() -> void:
	var here := stage_set()
	facing = float(world["climb_at"]) + PI
	_day = LifeCasting.air(world, 24.0, 7.5, 0.0, {"air": {"mist": 0.0, "haze_km": 15.0}, "sky": {"cover": 0.16, "high_cover": 0.62}})
	_rise = func(x: float, z: float) -> float:
		var y := 0.10 * noise(x * 0.24, z * 0.24) * smoothstep(1.0, 3.5, Vector2(x + 0.5, z).length()) + 0.025 * noise(x * 1.5, z * 1.5)
		return y - 30.0 * smoothstep(3.6, 74.0, -z) + 1.1 * noise(x * 0.05 + 2.0, z * 0.05) * smoothstep(8.0, 30.0, -z) + 0.6 * smoothstep(3.4, 10.0, absf(x + 1.0)) * smoothstep(-5.0, 1.0, z)
	_settle([["maker", -0.75, 0.05, PI - 0.60], ["learner", -1.78, -0.02, PI + 0.98], ["pointer", 1.95, -2.35, -0.20], ["watcher", 2.95, -1.95, 0.25]])
	sheet(_rise, ground_mat(TURF if float(world["rain_mm"]) > 700.0 else STRAW, STONE, {"mixed": 0.44, "tile_m": 1.9, "patch_m": 1.9}), 190.0, 220, Vector2(0, -34), 2.2)
	far_land(_day["air"], {"near": 150.0, "steepest": 20.0, "meets": _rise})
	var leaf := leaf_mat({"gust": 1.0})
	trees(scatter(90, 40.0, 110.0, 0.9, 0.0, func(x, z): return z < -38.0 and (z < -58.0 or absf(x) > 16.0)), leaf, _rise, "LOD0", 0.95)
	grass(900, _rise, {"dried": 0.35, "wind": 1.9}, 22.0, 0.60, -0.06, func(x, z): return not _worn(x, z, 0.8) and not (absf(x) < 1.1 and z > 0.4), 0.8)
	var stone := mat("life_rock", {"detail_m": 0.4, "film": 0.42, "film_colour": Color(0.40, 0.42, 0.28), "film_other": Color(0.52, 0.34, 0.12)})
	rocks(26, stone, _rise, 0.12, 0.8, func(i): return Vector2(_rng.randf_range(2.6, 9.0) * (1 if i % 2 else -1), _rng.randf_range(-7.0, 1.0)))
	for r in [[-4.3, -2.4, 1.7, "Rock_A"], [-5.9, -1.0, 2.3, "Rock_C"], [-3.3, -3.6, 0.8, "Rock_B"], [6.2, -1.6, 1.9, "Rock_B"]]:
		stand(LifeStage.model("pioneers", r[3]), stone, spot(r[0], r[1], float(_rise.call(r[0], r[1])) - 0.35 * r[2], r[2], 0.2))
	# The mark they have set up: flat stones, each on the last.
	var mark := Vector3(0.62, 0.0, -2.75)
	var high := float(_rise.call(mark.x, mark.z)) - 0.03
	for i in 8:
		var wide := 0.25 * pow(0.86, i) * _rng.randf_range(0.92, 1.08)
		var mesh := LifeStage.model("pioneers", ["Rock_A", "Rock_C", "Rock_B"][i % 3])
		var box := mesh.get_aabb()
		var size := wide * 2.0 / maxf(box.size.x, box.size.z)
		var flat := size * 0.42
		stand(mesh, stone, Transform3D(Basis(Vector3.UP, _rng.randf() * TAU) * Basis.from_scale(Vector3(size, flat, size)), Vector3(mark.x + _rng.randf_range(-0.018, 0.018), high - box.position.y * flat, mark.z + _rng.randf_range(-0.018, 0.018))))
		high += box.size.y * flat * 0.80
	# The cloud that lies in the valleys.
	drift(7, 90, {"room": Vector3(300, 4.0, 170), "middle": Vector3(0, -25.0, -140), "large": 24.0, "colour": _day["air"]["haze"], "lit": Color(1.0, 0.90, 0.78), "wind": Vector2(0.9, 0.0), "dense": 0.55})
	drift(7, 14, {"room": Vector3(70, 2.0, 30), "middle": Vector3(0, -14.0, -46), "large": 8.0, "colour": _day["air"]["haze"], "lit": Color(1.0, 0.92, 0.82), "wind": Vector2(1.1, 0.1), "dense": 0.16})
	drift(4, 50, {"room": Vector3(9, 1.6, 7), "middle": Vector3(0, 0.3, -2.0), "large": 0.0028, "colour": Color(1.0, 0.86, 0.62)})
	tell(here, _day["air"])
	var dawn := {"sky_light": 1.8, "fill": 0.30, "glow": 0.45}
	_wide(0.0, {"look": dawn, "fov": 32.0, "focus": [[0.0, 1.7], [2.8, 1.7], [5.8, 30.0]], "deep": 0.35, "eye": [[0.0, Vector3(0.10, 0.42, -1.15)], [7.2, Vector3(-0.05, 0.95, -0.75)]], "at": [[0.0, Vector3(0.66, 0.34, -2.8)], [7.2, Vector3(1.15, 0.72, -4.6)]]})
	_learns(CUT, dawn)
	_wide(WIDE, {"look": dawn, "fov": [[0.0, 42.0], [10.0, 50.0]], "focus": 5.4, "deep": 0.8, "eye": [[0.0, Vector3(-2.9, 0.95, 2.5)], [11.0, Vector3(-0.9, 2.15, 4.2)]], "at": [[0.0, Vector3(-0.2, 0.85, -1.6)], [11.0, Vector3(0.7, 0.70, -7.0)]]})
	words = [[0.8, CUT, "Stone set on stone, to find the way back by"], [CUT, WIDE, "They break stone to make an edge, and teach it"], [WIDE, INF, "From up here they can see everything that will be theirs"]]


# The mouth of a cave over a dry land: shade, a small fire, and hands left on the rock.
func _shelter() -> void:
	var here := stage_set()
	var parched := float(world["dry"])        # or only a dry corner of a green land
	facing = float(world["land_at"])
	_day = LifeCasting.air(world, -58.0, 30.0, 0.0, {"air": {"mist": 0.0012, "mist_high": 3.0}, "sky": {"cover": lerpf(0.30, 0.10, parched)}})
	_rise = func(x: float, z: float) -> float:
		var y := 0.07 * noise(x * 0.4, z * 0.4) * smoothstep(1.4, 3.0, Vector2(x, z).length()) + 0.018 * noise(x * 1.6, z * 1.6)
		return y - 2.8 * smoothstep(5.4, 20.0, -z) + 0.55 * noise(x * 0.05, z * 0.05) * smoothstep(9.0, 26.0, -z)
	var fire := Vector3(0.55, 0.0, -0.75)
	fire.y = _rise.call(fire.x, fire.z)
	_settle([["maker", -0.85, -0.45, PI + 1.45 - TAU + 0.35], ["learner", -0.55, -1.85, PI + 0.65 + PI], ["gatherer", 1.55, -0.45, 1.15], ["pointer", 2.1, -4.6, -0.10], ["watcher", 3.0, -4.5, 0.35]])
	var red := Color(0.45, 0.39, 0.32).lerp(Color(0.60, 0.40, 0.25), parched)
	sheet(_rise, ground_mat([3, red.lightened(0.12)], [4, red.darkened(0.25)], {"mixed": 0.42, "tile_m": 1.7, "patch_m": 1.8}), 170.0, 190, Vector2(0, -26), 1.9)
	far_land(_day["air"], {"near": 80.0, "steepest": 13.0, "parch": 0.4 * parched, "meets": _rise})
	trees(scatter(roundi(lerpf(54, 22, parched)), 16.0, 70.0, 0.8, 0.0), leaf_mat({"dried": 0.45 * parched}), _rise, "LOD0", 0.9)
	grass(roundi(lerpf(900, 420, parched)), _rise, {"dried": lerpf(0.40, 0.95, parched), "wind": 1.0}, 44.0, 0.5, 0.05, func(_x, z): return z < -6.5, 0.8)
	var stone := mat("life_rock", {"detail_m": 1.5, "tint": Color(0.55, 0.50, 0.44).lerp(Color(0.60, 0.45, 0.33), parched)})
	stand(_cave(), stone, Transform3D.IDENTITY)
	rocks(16, stone, _rise, 0.12, 0.8, func(i): return Vector2(_rng.randf_range(3.4, 5.6) * (1 if i % 2 else -1), _rng.randf_range(-5.6, 1.0)))
	_fire(fire, 0.8)
	# Hands held against the wall, and the colour blown over them.
	var wall := Vector3(-4.05, 1.30, -0.75)
	for i in 9:
		var d := Decal.new()
		d.texture_albedo = _hand_mark(i)
		d.size = Vector3(0.44, 2.4, 0.44)
		d.modulate = [Color(0.50, 0.13, 0.045), Color(0.60, 0.20, 0.05), Color(0.11, 0.05, 0.035)][i % 3]
		d.albedo_mix = 0.92
		d.position = wall + Vector3(0.0, 0.10 + 0.50 * noise(i * 3.1, 2.0) + 0.30 * (i % 3 - 1), -1.15 + 0.29 * i)
		d.basis = Basis(Vector3.BACK, -PI * 0.5) * Basis(Vector3.UP, PI * 0.5 + _rng.randf_range(-0.45, 0.45))
		_set.add_child(d)
	drift(4, 60, {"room": Vector3(6, 2.2, 5), "middle": Vector3(0, 0.3, -2.5), "large": 0.0030, "colour": Color(1.0, 0.86, 0.60)})
	tell(here, _day["air"])
	var within := {"sky_light": 0.85, "fill": 0.05, "exposure": 1.10, "ssao": 0.6, "shadow_m": 60.0, "glow": 0.5}
	_wide(0.0, {"look": within, "fov": 36.0, "focus": [[0.0, 1.5], [6.8, 3.2]], "deep": 0.45, "eye": [[0.0, Vector3(-2.55, 1.40, -1.45)], [7.2, Vector3(-0.9, 1.30, 0.75)]], "at": [[0.0, wall + Vector3(0.1, 0.10, -0.1)], [7.2, wall + Vector3(0.9, -0.15, -0.4)]]})
	_hands(CUT, -1.0, within)
	_wide(WIDE, {"look": within, "fov": [[0.0, 44.0], [10.0, 50.0]], "focus": 4.6, "deep": 0.85, "eye": [[0.0, Vector3(-1.9, 1.15, 2.6)], [11.0, Vector3(0.2, 1.55, 3.4)]], "at": [[0.0, Vector3(0.3, 0.95, -2.0)], [11.0, Vector3(0.9, 1.30, -6.0)]]})
	for s in shots:
		s["step"] = _burns(1.15, s["step"])
	words = [[0.8, CUT, "Someone put a hand to the rock, and it is there still"], [CUT, WIDE, "They break stone to make an edge, and teach it"], [WIDE, INF, "Shade, a fire and a wide view: this is a place to come back to"]]


# The hollow seen from within: a shell of rock, open ahead, cut along the line of its lip.
func _cave() -> ArrayMesh:
	var pts := PackedVector3Array()
	var idx := PackedInt32Array()
	var within := PackedFloat32Array()   # how far each point lies inside the lip
	var around := 160
	var up := 60
	for j in up + 1:
		for i in around + 1:
			var a := lerpf(-PI, PI, float(i) / around)       # 0 is behind the eye
			var e := lerpf(-0.10, PI * 0.5, float(j) / up)
			var dir := Vector3(sin(a) * cos(e), sin(e), cos(a) * cos(e))
			var lumps := 1.0 + 0.16 * _noise.get_noise_3d(dir.x * 3.0, dir.y * 3.0, dir.z * 3.0) + 0.07 * _noise.get_noise_3d(dir.x * 9.0, dir.y * 14.0, dir.z * 9.0) + 0.025 * _noise.get_noise_3d(dir.x * 30.0, dir.y * 44.0, dir.z * 30.0)
			var p := dir * Vector3(4.7, 3.15, 5.6) * lumps
			var lip := -3.5 + 0.9 * _noise.get_noise_2d(p.x * 0.35, p.y * 0.35) + 0.25 * _noise.get_noise_2d(p.x * 1.6, p.y * 1.6) - 0.20 * absf(p.x)
			within.append(p.z - lip)
			pts.append(p)
	# Only what hangs together with the wall behind the eye is rock: a scrap by itself would float in the opening.
	var joined := {(up / 2) * (around + 1) + around / 2: true}
	var reached := joined.keys()
	while not reached.is_empty():
		var v: int = reached.pop_back()
		for near in [v - 1, v + 1, v - around - 1, v + around + 1, v - around, v + around]:   # (every edge of the mesh)
			if near >= 0 and near < within.size() and within[near] >= 0.0 and not joined.has(near):
				joined[near] = true
				reached.append(near)
	var cuts := {}   # an edge that crosses the lip -> its point there
	for j in up:
		for i in around:
			var k := j * (around + 1) + i
			for t: Array in [[k, k + 1, k + around + 1], [k + 1, k + around + 2, k + around + 1]]:
				var kept := PackedInt32Array()
				for q in 3:
					var v0: int = t[q]
					var v1: int = t[(q + 1) % 3]
					if joined.has(v0):
						kept.append(v0)
					if joined.has(v0) != joined.has(v1):
						var edge := Vector2i(mini(v0, v1), maxi(v0, v1))
						if not cuts.has(edge):
							cuts[edge] = pts.size()
							pts.append(pts[v0].lerp(pts[v1], within[v0] / (within[v0] - within[v1])))
						kept.append(cuts[edge])
				for q in range(1, kept.size() - 1):
					idx.append_array([kept[0], kept[q], kept[q + 1]])
	var nrm := PackedVector3Array()
	nrm.resize(pts.size())
	for t in idx.size() / 3:
		var n := (pts[idx[t * 3 + 2]] - pts[idx[t * 3]]).cross(pts[idx[t * 3 + 1]] - pts[idx[t * 3]])
		for q in 3:
			nrm[idx[t * 3 + q]] += n
	for i in nrm.size():
		nrm[i] = nrm[i].normalized() if nrm[i].length_squared() > 0.0 else Vector3.UP
		if nrm[i].dot(pts[i]) > 0.0:
			nrm[i] = -nrm[i]
	return _mesh(pts, nrm, idx)


# A hand left clear in a cloud of blown colour.
func _hand_mark(which: int) -> ImageTexture:
	var px := 128
	var img := Image.create_empty(px, px, true, Image.FORMAT_RGBA8)
	var spread := 0.85 + 0.12 * (which % 3)
	var bones := [[Vector2(0, 0.16), Vector2(0, -0.02), 0.135]]
	for f in [[-0.62, 0.27, 0.031], [-0.24, 0.34, 0.034], [0.03, 0.37, 0.035], [0.30, 0.33, 0.032]]:
		var a: float = float(f[0]) * 0.62 * spread
		bones.append([Vector2(sin(a), -cos(a)) * 0.10 + Vector2(float(f[0]) * 0.12, 0), Vector2(sin(a), -cos(a)) * float(f[1]) + Vector2(float(f[0]) * 0.12, 0), f[2]])
	bones.append([Vector2(0.08, 0.14), Vector2(0.255, -0.045), 0.038])
	var turned := -1.0 if which % 4 == 1 else 1.0
	for y in px:
		for x in px:
			var p := Vector2((x + 0.5) / px - 0.5, (y + 0.5) / px - 0.5)
			var q := Vector2(p.x * turned, p.y - 0.04)
			var far := 9.0
			for b: Array in bones:
				var ab: Vector2 = b[1] - b[0]
				var h := clampf((q - b[0]).dot(ab) / maxf(ab.length_squared(), 1e-6), 0.0, 1.0)
				far = minf(far, (q - b[0] - ab * h).length() - float(b[2]))
			var cloud := (1.0 - smoothstep(0.02, 0.16, far + 0.05 * noise(x * 0.21 + which * 31.0, y * 0.21))) * smoothstep(-0.010, 0.012, far)
			cloud *= 0.72 + 0.5 * noise(x * 1.3, y * 1.3 + which * 17.0)
			img.set_pixel(x, y, Color(1, 1, 1, clampf(cloud, 0.0, 1.0) * smoothstep(0.5, 0.42, p.length())))
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)
