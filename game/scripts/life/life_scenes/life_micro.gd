# What only a lens can show: single cells in their own water, each about its own business. One divides
# in front of the eye; others divide in their own time, swim, bend, and get in each other's way. A set
# for the scenes of first life, which give it its colours.
class_name LifeMicro
extends RefCounted

var _cells := []             # [node, place, own, how it lives, basis]
var _hero: MeshInstance3D

enum { DIVIDES, DRIFTS, SWIMS, WRITHES, TURNS }


# tones: [skin, within, knot] for each of the kinds that live here. `room`: how far to each side they lie.
func _init(scene: LifeScene, tones: Array, count := 26, hero_at := Vector3(0.18, 0.02, -3.4)) -> void:
	var rng := scene._rng
	var skins := []
	for t: Array in tones:
		skins.append(scene.mat("life_cell", {"skin": t[0], "within": t[1], "knot": t[2]}))
	var helix := PackedVector3Array()
	for i in 80:
		var u := i / 79.0
		helix.append(Vector3(0.17 * cos(u * TAU * 3.5), 0.17 * sin(u * TAU * 3.5), (u - 0.5) * 2.3))
	var curl := scene.tube(helix, func(u: float) -> float: return 0.085 * pow(sin(PI * clampf(u * 0.96 + 0.02, 0.0, 1.0)), 0.35), 8)
	_hero = _put(scene, LifeStage.model("microbes", "Cell_Ball"), skins[0], hero_at, 0.62, DIVIDES, Basis.from_euler(Vector3(0.2, 0.15, 0.35)), 0.0)
	for i in count:
		var deep := lerpf(-1.9, -15.0, pow((i + 0.5) / count, 0.85))
		var side := absf(deep)
		var p := Vector3(rng.randf_range(-0.62, 0.62) * side, rng.randf_range(-0.33, 0.33) * side, deep)
		if deep > -5.5 and Vector2(p.x - hero_at.x, p.y - hero_at.y).length() < 1.15:
			p.x += signf(p.x - hero_at.x) * 1.3
		var lives: int = [DIVIDES, SWIMS, DIVIDES, WRITHES, DRIFTS, TURNS, DIVIDES][i % 7]
		var mesh: Mesh = LifeStage.model("microbes", {DIVIDES: "Cell_Ball", SWIMS: "Cell_Rod", WRITHES: "Cell_Thread", DRIFTS: "Cell_Rod"}.get(lives, "Cell_Ball")) if lives != TURNS else curl
		var size := rng.randf_range(0.30, 0.62) if lives != WRITHES else rng.randf_range(0.30, 0.46)
		_put(scene, mesh, skins[(i * 5 + int(rng.randf() * 2.0)) % skins.size()], p, size, lives, Basis.from_euler(Vector3(rng.randf() * TAU, rng.randf() * TAU, rng.randf() * TAU)), rng.randf())


func _put(scene: LifeScene, mesh: Mesh, m: Material, at: Vector3, size: float, lives: int, turn: Basis, own: float) -> MeshInstance3D:
	var it := scene.stand(mesh, m, Transform3D(turn.scaled(Vector3.ONE * size), at), null, false)
	it.set_instance_shader_parameter("own", own)
	it.extra_cull_margin = 1.0
	if lives == WRITHES:
		it.set_instance_shader_parameter("writhe", 0.30)
	_cells.append([it, at, own, lives, turn, size])
	return it


func move(u: float) -> void:
	for c: Array in _cells:
		var it: MeshInstance3D = c[0]
		var own: float = c[2]
		var hero := it == _hero
		var at: Vector3 = c[1] + Vector3(sin(u * 0.21 + own * 9.0), cos(u * 0.17 + own * 7.0), 0.4 * sin(u * 0.13 + own * 5.0)) * (0.05 if hero else 0.16)
		var turn: Basis = c[4]
		match int(c[3]):
			DIVIDES:
				# Draws in at the waist and parts; the halves round off and lie by each other.
				var part := smoothstep(0.0, 1.0, clampf((u + (own * 12.0 - 5.0 if not hero else -1.4)) / 7.5, 0.0, 1.0))
				it.set_instance_shader_parameter("split", lerpf(-0.34, 0.27, part) + 0.02 * sin(u * 2.0 + own * 20.0))
				turn = Basis(Vector3(own - 0.5, 0.7, 0.3).normalized(), u * (0.04 if hero else 0.05 + 0.08 * own)) * turn
			SWIMS:
				# In bursts, tumbling between them.
				var burst := u * 0.55 + own * 6.0
				var leg := floorf(burst)
				var on := smoothstep(0.0, 0.75, burst - leg)
				var a := _way(leg + own * 31.0)
				var b := _way(leg + 1.0 + own * 31.0)
				at += _wander(leg, own) + a * on * 1.1
				var way := a.slerp(b, smoothstep(0.75, 1.0, burst - leg)).normalized()
				turn = Basis(Quaternion(Vector3.RIGHT, way)) * Basis(Vector3.RIGHT, u * 5.0)
			TURNS:
				# A corkscrew: it goes forward as it turns.
				var way := _way(own * 77.0)
				turn = Basis(Quaternion(Vector3.BACK, way)) * Basis(Vector3.BACK, u * 3.6)
				at += way * (fposmod(u * 0.28 + own * 5.0, 5.0) - 2.5)
			_:
				turn = Basis(Vector3(own - 0.5, 0.7, 0.3).normalized(), u * (0.05 + 0.07 * own)) * turn
		it.transform = Transform3D(turn.scaled(Vector3.ONE * float(c[5])), at)


static func _way(n: float) -> Vector3:
	return Vector3(sin(n * 12.9898), 0.6 * sin(n * 78.233), 0.5 * sin(n * 37.719)).normalized()


# Where so many bursts have brought it: they fold back on themselves, so it stays about.
static func _wander(leg: float, own: float) -> Vector3:
	var at := Vector3.ZERO
	for k in int(fposmod(leg, 6.0)):
		at += _way(floorf(leg / 6.0) * 6.0 + k + own * 31.0) * 1.1
	return at * 0.8
