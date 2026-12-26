# A plated animal on eight legs (assets/art/src/early_sea.py), out of the water for the first time: it goes
# on feet that stay where they are set down, in short runs with long waits between them.
class_name LifeScuttler
extends RefCounted

const HIPS := [[0.185, 0.135, -0.235, -0.24], [0.195, 0.135, -0.130, -0.08], [0.195, 0.130, -0.020, 0.10], [0.180, 0.125, 0.090, 0.28]]   # x, y, z, and how far back its foot stands from it
const UPPER := 0.30
const LOWER := 0.385
const WIDE := 0.455          # how far out a foot stands from its joint
const STRIDE := 0.42         # in lengths of its body
const DUTY := 0.68

var it := Node3D.new()
var path := Callable()       # metres gone -> [x, z]
var goes := []               # [[seconds, metres gone]..], evenly between
var size := 0.34
var high: Callable           # the ground, (x, z) -> y

var _legs := []
var _arms := []


func _init(scene: LifeScene, m: Material, how: Dictionary) -> void:
	path = how["path"]
	goes = how["goes"]
	size = how.get("size", 0.34)
	high = how["high"]
	scene._set.add_child(it)
	scene.stand(LifeStage.model("scuttler", "Scuttler"), m, Transform3D.IDENTITY, it)
	for i in HIPS.size():
		for side: float in [-1.0, 1.0]:
			# Neighbours step in turn, and so do the two sides.
			_legs.append([scene.stand(LifeStage.model("scuttler", "Leg_Upper"), m, Transform3D.IDENTITY, it), scene.stand(LifeStage.model("scuttler", "Leg_Lower"), m, Transform3D.IDENTITY, it),
				HIPS[i], side, fposmod(i * 0.27 + (0.5 if side > 0.0 else 0.0), 1.0)])
	for side: float in [-1.0, 1.0]:
		_arms.append([scene.stand(LifeStage.model("scuttler", "Arm"), m, Transform3D.IDENTITY, it), scene.stand(LifeStage.model("scuttler", "Pincer"), m, Transform3D.IDENTITY, it), side])


func gone(s: float) -> float:
	var last := goes.size() - 1
	if s <= goes[0][0]:
		return goes[0][1]
	for i in last:
		if s < goes[i + 1][0]:
			return lerpf(goes[i][1], goes[i + 1][1], smoothstep(0.0, 1.0, inverse_lerp(goes[i][0], goes[i + 1][0], s)))
	return goes[last][1]


# Where its body is with `d` metres gone, level.
func _there(d: float) -> Transform3D:
	var a: Vector2 = path.call(d)
	var b: Vector2 = path.call(d + 0.02)
	var way := (b - a).normalized()
	var at := Vector3(a.x, high.call(a.x, a.y), a.y)
	var ahead := Vector3(way.x, 0, way.y)
	var front: Vector3 = at + ahead * size * 0.3
	var back: Vector3 = at - ahead * size * 0.3
	front.y = high.call(front.x, front.z)
	back.y = high.call(back.x, back.z)
	return Transform3D(Basis.looking_at((front - back).normalized(), Vector3.UP).scaled(Vector3.ONE * size), Vector3(at.x, (front.y + back.y) * 0.5, at.z))


func move(s: float) -> void:
	var d := gone(s)
	var pace := clampf((gone(s + 0.1) - gone(s - 0.1)) / 0.2 / (0.16 * size / 0.34), 0.0, 1.0)
	var step := d / (STRIDE * size)
	var here := _there(d)
	here.origin.y += size * (0.012 * sin(step * TAU * 2.0) * pace - 0.030 * (1.0 - pace) * smoothstep(-0.2, 0.6, sin(s * 0.7)))
	here.basis = here.basis * Basis(Vector3.BACK, 0.03 * sin(step * TAU) * pace) * Basis(Vector3.RIGHT, 0.02 * sin(s * 0.9))
	it.transform = here
	var inside := here.affine_inverse()
	for l: Array in _legs:
		var hip: Array = l[2]
		var side: float = l[3]
		var top := Vector3(float(hip[0]) * side, hip[1], hip[2])
		var p := step + float(l[4])
		var n := floorf(p)
		var u := p - n
		var up := 0.0
		var foot := _print(n, l)
		if u > DUTY:
			var k := (u - DUTY) / (1.0 - DUTY)
			foot = foot.lerp(_print(n + 1.0, l), smoothstep(0.0, 1.0, k))
			up = sin(k * PI) * 0.13 * size
		foot.y = float(high.call(foot.x, foot.z)) + up
		_bend(l[0], l[1], top, inside * foot, Vector3(side * 0.35, 1.0, float(hip[3]) * 0.6), UPPER, LOWER)
	for a: Array in _arms:
		# Held before it, opening and feeling about.
		var side: float = a[2]
		var feel := 0.5 + 0.5 * sin(s * 1.1 + side * 1.4)
		var root := Vector3(0.115 * side, 0.115, -0.435)
		var tip := Vector3(side * (0.15 + 0.05 * feel), 0.075 + 0.045 * sin(s * 0.83 + side), -0.80 - 0.05 * feel)
		_bend(a[0], a[1], root, tip, Vector3(side * 1.0, 0.5, 0.0), 0.24, 0.27)


# Where a foot is set down in one of its strides: under the leg as the body comes over it.
func _print(n: float, l: Array) -> Vector3:
	var hip: Array = l[2]
	var there := _there(maxf((n - float(l[4]) + DUTY * 0.5) * STRIDE * size, -9.0))
	return there * Vector3((float(hip[0]) + WIDE) * float(l[3]), 0.0, float(hip[2]) + float(hip[3]))


# Two rods from `top` to `end`, their joint toward `out`.
static func _bend(a: Node3D, b: Node3D, top: Vector3, end: Vector3, out: Vector3, l1: float, l2: float) -> void:
	var to := end - top
	var far := clampf(to.length(), absf(l1 - l2) + 0.01, l1 + l2 - 0.004)
	var way := to.normalized()
	var over := (out - way * out.dot(way)).normalized()
	var c := (l1 * l1 + far * far - l2 * l2) / (2.0 * l1 * far)
	var joint := top + (way * c + over * sqrt(maxf(1.0 - c * c, 0.0))) * l1
	a.transform = Transform3D(_hang(joint - top, over), top)
	b.transform = Transform3D(_hang(top + way * far - joint, over), joint)


# A rod that is built hanging down, turned to point along `way`.
static func _hang(way: Vector3, face: Vector3) -> Basis:
	var y := -way.normalized()
	var x := face.cross(y).normalized()
	return Basis(x, y, x.cross(y))
