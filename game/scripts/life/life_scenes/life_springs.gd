# The first life, where the planet's own heat comes up through the floor of the sea: chimneys the hot water
# has built, what clings to them, and the pores of the rock where it began. Under a volcano's shallows the
# day comes down to them ("springs"); where the sea has no shallows it is always night ("vents").
extends LifeScene

const THREADS := 6.4
const PORES := 11.4
const FIELD := 24.4

var _night := false


func build() -> void:
	_night = part["make"] == "vents"
	opens = LifeStage.SMOKE
	closes = LifeStage.SMOKE
	matter = {LifeStage.SMOKE: [Color(0.30, 0.35, 0.38), Color(0.03, 0.045, 0.055)] if _night else [Color(0.62, 0.64, 0.56), Color(0.12, 0.17, 0.17)]}
	var water: Dictionary
	var look: Dictionary
	if _night:
		water = {"sea": 3.4, "water": Color(0.050, 0.150, 0.215), "murk": 0.085, "beams": 0.0, "fade": 0.35}
		look = {"ambient": [Color(0.16, 0.30, 0.44), 1.15], "glow": 0.5}
	else:
		var here := LifeCasting.sea(world, 0.9)
		water = {"sea": 6.5, "water": (here["water"] as Color).lerp(Color(0.13, 0.24, 0.17), 0.30), "murk": 0.075, "beams": here["beams"], "fade": 0.55}
		look = {"sun": [LifeCasting.way(38.0, 58.0), Color(1.0, 0.95, 0.80), 2.5], "ambient": [Color(0.40, 0.64, 0.64), 0.85], "shadow_m": 18.0, "glow": 0.45}
	var field := _field(water)
	var step := _field_step(field, look)
	var path := [[0.0, Vector3(-3.3, 4.3, 6.2)], [3.4, Vector3(-1.7, 1.6, 3.1)], [7.0, Vector3(-0.85, 1.75, 0.75)]]
	shot(0.0, {"set": field[0], "sea": true, "look": look, "fov": 50.0, "still": 6.4, "sway": 0.6, "eye": path,
		"at": [[0.0, Vector3(-0.2, 1.0, -3.4)], [3.4, Vector3(0.2, 1.5, -2.8)], [7.0, Vector3(0.36, 2.05, -2.4)]], "step": step})
	_threads(water, look)
	_pores(water)
	shot(FIELD, {"set": field[0], "sea": true, "look": look, "fov": 54.0, "again": 0.0, "still": 8.0, "sway": 0.6,
		"eye": [[0.0, Vector3(-2.5, 0.75, 2.3)], [26.0, Vector3(1.55, 1.30, 1.7)]], "at": [[0.0, Vector3(0.5, 2.15, -3.0)], [26.0, Vector3(0.0, 2.0, -3.4)]], "step": step})
	if _night:
		words = [[0.8, THREADS, "No light reaches here. The heat of the rock does"], [THREADS, PORES, "They live on what the hot water carries"],
			[PORES, FIELD, "In the pores of the stone, the first of them divide"], [FIELD, INF, "No light reaches here. The heat of the rock does"]]
	else:
		words = [[0.8, THREADS, "Hot springs in the shallows, under a mountain that burns"], [THREADS, PORES, "They live on what the hot water carries"],
			[PORES, FIELD, "In the pores of the stone, the first of them divide"], [FIELD, INF, "Hot springs in the shallows, under a mountain that burns"]]


# The chimneys: [the set, their heights, what follows the eye, the lamp].
func _field(water: Dictionary) -> Array:
	var here := stage_set()
	var bed := func(x: float, z: float) -> float:
		return 0.55 * noise(x * 0.22, z * 0.22) + 0.16 * noise(x * 1.1, z * 1.1) - 0.05
	var dark := [4, Color(0.125, 0.11, 0.105)] if _night else [4, Color(0.20, 0.185, 0.175)]
	var crust := [5, Color(0.19, 0.11, 0.070)] if _night else [5, Color(0.42, 0.31, 0.15)]
	sheet(bed, ground_mat(dark, crust, {"mixed": 0.48, "film": 0.34, "film_colour": Color(0.50, 0.44, 0.34) if _night else Color(0.62, 0.52, 0.24), "film_other": Color(0.42, 0.22, 0.08), "tile_m": 1.7}), 46.0, 130, Vector2(0, -4), 1.5)
	var rock := mat("life_rock", {"film": 0.62 if _night else 0.70, "film_colour": Color(0.72, 0.66, 0.52) if _night else Color(0.70, 0.56, 0.22), "film_other": Color(0.62, 0.30, 0.10), "heat": 1.0 if _night else 0.5, "detail_m": 0.32,
		"tint": Color.WHITE if _night else Color(1.35, 1.30, 1.22)})
	var threads := mat("life_plant", {"size": 0.34, "wind": 2.2, "tint": Color.WHITE if _night else Color(1.0, 0.86, 0.52)})
	var clump := tuft(22, 0.15)
	var spires := [[Vector3(0.35, 0, -2.4), "Vent_A", 1.0], [Vector3(-2.3, 0, -4.4), "Vent_B", 1.15], [Vector3(2.9, 0, -5.4), "Vent_B", 1.0], [Vector3(-0.6, 0, -8.0), "Vent_A", 1.35], [Vector3(-4.8, 0, -7.6), "Vent_A", 1.0], [Vector3(1.7, 0, -0.4), "Vent_B", 0.42], [Vector3(5.6, 0, -9.0), "Vent_A", 1.2], [Vector3(-7.5, 0, -11.0), "Vent_A", 1.5], [Vector3(3.2, 0, -12.0), "Vent_A", 1.6]]
	for i in spires.size():
		var v: Array = spires[i]
		var p: Vector3 = v[0]
		p.x += _rng.randf_range(-0.3, 0.3) * (0.0 if i == 0 else 1.0)
		p.y = bed.call(p.x, p.z)
		var stood := Transform3D(Basis(Vector3.UP, i * 1.9).scaled(Vector3.ONE * float(v[2])), p)
		var spire := stand(LifeStage.model("microbes", v[1]), rock, stood)
		var tall: float = (2.45 if v[1] == "Vent_A" else 1.6) * float(v[2])
		spire.set_instance_shader_parameter("mouth", tall)
		var top := p + Vector3.UP * tall
		drift(3, 170 if i < 4 else 70, {"room": Vector3(1.0, 3.8 if _night else 3.2, 1.0) * float(v[2]), "middle": top, "large": 0.19 * float(v[2]), "colour": Color(0.235, 0.25, 0.27) if _night else Color(0.40, 0.42, 0.38)})
		if i < 3 or i == 5:
			strew(clump, threads, warm_side(spire.mesh, stood, tall, 900 if i == 0 else 380), false)
		if i < 3:
			_ember(top + Vector3(0, 0.12, 0.16), 0.6 if _night else 0.35, 1.7)
	# What the vents have let fall, and what lives about their feet.
	rocks(26, rock, bed, 0.10, 0.55, func(_i): return Vector2(_rng.randf_range(-6, 6), _rng.randf_range(-10, 2.0)))
	var lamp: OmniLight3D = null
	if _night:
		lamp = OmniLight3D.new()
		lamp.light_color = Color(0.62, 0.86, 1.0)
		lamp.light_energy = 7.5
		lamp.omni_range = 15.0
		lamp.omni_attenuation = 0.9
		here.add_child(lamp)
	else:
		drift(0, 340, {"room": Vector3(9, 6.2, 11), "middle": Vector3(0, 0.0, -3.5), "large": 0.030, "share": 0.9})
	var round_it := sea_round()
	drift(1, 520, {"room": Vector3(12, 6, 12), "large": 0.010, "colour": Color(0.62, 0.78, 0.85) if _night else Color(0.95, 0.90, 0.66)})
	tell(here, water)
	return [here, round_it, lamp]


func _field_step(field: Array, _look: Dictionary) -> Callable:
	return func(_u: float, _d: float) -> void:
		field[1].position = _eye
		if field[2] != null:
			field[2].position = _eye + Vector3(-0.9, 0.9, -0.6)


func _ember(at: Vector3, energy: float, reach: float) -> OmniLight3D:
	var glow := OmniLight3D.new()
	glow.light_color = Color(1.0, 0.42, 0.14)
	glow.light_energy = energy
	glow.omni_range = reach
	glow.position = at
	_set.add_child(glow)
	return glow


# A hand's breadth of the hot rock: threads thick as fur, combed by the water that comes out of it.
func _threads(water: Dictionary, look: Dictionary) -> void:
	var here := stage_set()
	var knolls := func(x: float, z: float) -> float:
		return 0.55 * noise(x * 0.42 + 11.0, z * 0.42) + 0.16 * noise(x * 1.5, z * 1.5) + 0.035 * noise(x * 6.0, z * 6.0)
	sheet(knolls, ground_mat([4, Color(0.17, 0.13, 0.11)], [5, Color(0.50, 0.33, 0.12)], {"mixed": 0.46, "film": 0.42, "film_colour": Color(0.66, 0.60, 0.46), "film_other": Color(0.52, 0.24, 0.07), "tile_m": 2.2, "patch_m": 0.8}), 22.0, 130, Vector2(0, -5), 1.4)
	var pale := tuft(18, 0.62, 0.010, Color(0.52, 0.44, 0.34), Color(0.95, 0.92, 0.86))
	var rust := tuft(12, 0.34, 0.013, Color(0.36, 0.14, 0.05), Color(0.90, 0.52, 0.16))
	var spots := [[], []]
	for i in 2200:
		var z := _rng.randf_range(-11.0, 2.0)
		var x := _rng.randf_range(-0.75, 0.75) * (4.0 - z)
		var thick := noise(x * 0.7 + 3.0, z * 0.7)
		if thick < -0.04:
			continue
		var up := Vector3(-(float(knolls.call(x + 0.1, z)) - float(knolls.call(x - 0.1, z))) * 5.0, 1.0, -(float(knolls.call(x, z + 0.1)) - float(knolls.call(x, z - 0.1))) * 5.0).normalized()
		var side := up.cross(Vector3(0.3, 0.2, 0.9)).normalized().rotated(up, _rng.randf() * TAU)
		spots[1 if noise(x * 0.5 + 9.0, z * 0.5) > 0.10 else 0].append([Transform3D(Basis(side, up, side.cross(up)).scaled(Vector3.ONE * _rng.randf_range(0.6, 1.4) * (0.75 + thick)), Vector3(x, float(knolls.call(x, z)) - 0.02, z)), _rng.randf()])
	var fur := mat("life_plant", {"size": 0.9, "wind": 3.4})
	strew(pale, fur, spots[0], false)
	strew(rust, fur, spots[1], false)
	# Hot water wells up behind them.
	for at: Vector3 in [Vector3(1.5, 0, -3.4), Vector3(-2.2, 0, -5.0), Vector3(0.2, 0, -7.4)]:
		var from := at + Vector3.UP * (float(knolls.call(at.x, at.z)) - 0.1)
		drift(3, 120, {"room": Vector3(0.9, 3.4, 0.9), "middle": from, "large": 0.24, "colour": Color(0.26, 0.27, 0.28) if _night else Color(0.44, 0.45, 0.40)})
		_ember(from + Vector3(0, 0.35, 0.3), 1.5, 2.6)
	var round_it := sea_round()
	drift(1, 260, {"room": Vector3(9, 3.5, 9), "middle": Vector3(0, 0, -3), "large": 0.02, "colour": Color(0.95, 0.86, 0.66), "share": 0.9})
	var lamp := OmniLight3D.new()
	lamp.light_color = Color(0.72, 0.90, 1.0)
	lamp.light_energy = 2.6 if _night else 0.0
	lamp.omni_range = 9.0
	here.add_child(lamp)
	tell(here, water)
	tell(here, {"murk": 0.15, "sea": 3.4 if _night else 4.0})
	var near := look.duplicate()
	near["blur"] = 0.16
	near["shadow_m"] = 12.0
	shot(THREADS, {"sea": true, "look": near, "fov": 34.0, "focus": 2.7, "deep": 0.25, "sway": 0.8,
		"eye": [[0.0, Vector3(-1.2, 1.45, 3.5)], [5.2, Vector3(-0.1, 1.00, 1.8)]], "at": [[0.0, Vector3(0.0, 0.32, -1.2)], [5.2, Vector3(0.2, 0.42, -1.0)]],
		"step": func(_u: float, _d: float) -> void:
			round_it.position = _eye
			lamp.position = _eye + Vector3(-1.4, 1.2, -0.6)})


# Inside the stone: chambers no wider than a hair, warm, and the first cells in them.
func _pores(water: Dictionary) -> void:
	var here := stage_set()
	var wall := mat("life_rock", {"film": 0.35, "film_colour": Color(0.70, 0.52, 0.22), "film_other": Color(0.40, 0.22, 0.10), "detail_m": 1.5, "tint": Color(1.1, 1.0, 0.86)})
	for i in 34:
		var a := TAU * i / 34.0 * 3.0 + _rng.randf() * 0.5
		var deep := lerpf(-3.2, -17.0, (i + _rng.randf()) / 34.0)
		var big := _rng.randf_range(1.5, 3.0)
		var out := 1.75 + 0.62 * big + 0.18 * absf(deep) + _rng.randf_range(0.0, 0.7)
		stand(LifeStage.model("pioneers", ["Rock_A", "Rock_B", "Rock_C"][i % 3]), wall, Transform3D(Basis.from_euler(Vector3(_rng.randf(), _rng.randf(), _rng.randf()) * TAU).scaled(Vector3.ONE * big), Vector3(cos(a) * out * 1.25, sin(a) * out * 0.80, deep)), null, false)
	var micro := LifeMicro.new(self, [
		[Color(1.0, 0.66, 0.34), Color(0.32, 0.10, 0.03), Color(1.0, 0.92, 0.62)],
		[Color(0.72, 0.58, 0.95), Color(0.13, 0.05, 0.24), Color(0.95, 0.85, 1.0)],
		[Color(0.94, 0.88, 0.66), Color(0.24, 0.19, 0.07), Color(1.0, 1.0, 0.86)]], 22)
	for hot: Array in [[Vector3(1.6, -1.9, -7.5), 5.0], [Vector3(-2.6, 1.2, -11.0), 4.0]]:
		_ember(hot[0], hot[1], 9.0).light_color = Color(1.0, 0.62, 0.32)
	var lamp := OmniLight3D.new()
	lamp.light_color = Color(0.70, 0.84, 1.0)
	lamp.light_energy = 4.0
	lamp.omni_range = 9.0
	lamp.position = Vector3(-1.6, 1.8, -0.4)
	here.add_child(lamp)
	var round_it := sea_round()
	drift(1, 240, {"room": Vector3(10, 7, 12), "middle": Vector3(0, -3.5, -5), "large": 0.028, "colour": Color(1.0, 0.80, 0.50)})
	drift(3, 60, {"room": Vector3(1.8, 6.0, 1.8), "middle": Vector3(0.8, -3.2, -9.0), "large": 0.7, "colour": Color(0.20, 0.13, 0.09)})
	tell(here, water)
	tell(here, {"sea": 6.0, "water": Color(0.085, 0.052, 0.045), "murk": 0.095, "beams": 0.0, "fade": 0.0})
	shot(PORES, {"sea": true, "look": {"ambient": [Color(0.62, 0.50, 0.44), 0.8], "glow": 0.6, "blur": 0.13}, "fov": 46.0, "focus": [[0.0, 7.0], [2.2, 3.7], [12.0, 3.0]], "deep": 0.45, "sway": 0.7,
		"eye": [[0.0, Vector3(0.6, -0.25, 2.6)], [2.6, Vector3(0.12, 0.0, 0.45)], [13.0, Vector3(-0.22, 0.08, -0.55)]],
		"at": [[0.0, Vector3(0.0, 0.0, -4.0)], [2.6, Vector3(0.14, 0.02, -3.4)], [13.0, Vector3(0.10, 0.03, -3.4)]], "roll": [[0.0, -0.10], [13.0, 0.06]],
		"step": func(u: float, _d: float) -> void:
			micro.move(u)
			round_it.position = _eye})


# Spots on a chimney where the water is warm and not too hot: in patches, under its mouth and above its foot.
func warm_side(mesh: Mesh, stood: Transform3D, tall: float, count: int) -> Array:
	var arrays := mesh.surface_get_arrays(0)
	var pts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var nrm: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var out := []
	for tries in count * 12:
		if out.size() >= count:
			break
		var i := _rng.randi() % pts.size()
		var p := stood * pts[i]
		var high := (p.y - stood.origin.y) / tall
		if high < 0.16 or high > 0.80 or _noise.get_noise_3d(p.x * 2.3, p.y * 2.3, p.z * 2.3) < 0.04 + 0.35 * absf(high - 0.48):
			continue
		var up := ((stood.basis * nrm[i]).normalized() + Vector3.UP * 0.35).normalized()
		var side := up.cross(Vector3(0.31, 0.2, 0.93)).normalized().rotated(up, _rng.randf() * TAU)
		out.append([Transform3D(Basis(side, up, side.cross(up)).scaled(Vector3.ONE * _rng.randf_range(0.55, 1.25)), p), _rng.randf()])
	return out
