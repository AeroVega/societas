# Half a fish on four lobes (assets/art/src/early_sea.py), hauling itself up a bank of mud: it leans on one
# front lobe and the other hind one, swings its body round them, and rests.
class_name LifeMudwalker
extends LifeScuttler

const LEVER := [[Vector3(0.088, 0.052, -0.165), "Lobe_Fore", 0.0], [Vector3(0.060, 0.048, 0.165), "Lobe_Hind", 0.5]]
const HAUL := 0.30           # how far one lean takes it, in lengths

var _lobes := []


func _init(scene: LifeScene, m: Material, how: Dictionary) -> void:
	path = how["path"]
	goes = how["goes"]
	size = how.get("size", 0.6)
	high = how["high"]
	scene._set.add_child(it)
	var body := scene.stand(LifeStage.model("mudwalker", "Walker"), m, Transform3D.IDENTITY, it)
	body.set_instance_shader_parameter("pace", 1.0)
	for l: Array in LEVER:
		for side: float in [-1.0, 1.0]:
			_lobes.append([scene.stand(LifeStage.model("mudwalker", l[1]), how["lobes"], Transform3D.IDENTITY, it), l[0], side, float(l[2]) + (0.5 if side > 0.0 else 0.0)])


func move(s: float) -> void:
	var d := gone(s)
	var pace := clampf((gone(s + 0.1) - gone(s - 0.1)) / 0.2 / (0.12 * size), 0.0, 1.0)
	var step := d / (HAUL * 2.0 * size)
	var here := _there(d)
	# Its whole body swings as it goes, and heaves up on each lean.
	var turn := 0.24 * sin(step * TAU) * smoothstep(0.0, 0.3, pace + 0.35)
	here.origin.y += size * (0.004 + 0.022 * absf(sin(step * TAU)) * pace)
	here.basis = here.basis * Basis(Vector3.UP, turn) * Basis(Vector3.BACK, 0.10 * sin(step * TAU) * pace) * Basis(Vector3.RIGHT, 0.05 * absf(sin(step * TAU)) * pace + 0.020 * sin(s * 1.6))
	it.transform = here
	for l: Array in _lobes:
		var p := fposmod(step + float(l[3]), 1.0)
		var side: float = l[2]
		# Planted it goes from ahead to behind; lifted, back again.
		var back := lerpf(-0.75, 0.75, p / 0.6) if p < 0.6 else lerpf(0.75, -0.75, smoothstep(0.0, 1.0, (p - 0.6) / 0.4))
		var up := 0.0 if p < 0.6 else sin((p - 0.6) / 0.4 * PI) * 0.55
		var b := Basis(Vector3.UP, -back * side if side > 0.0 else back) * Basis(Vector3.BACK, side * (up - 0.24))
		if side < 0.0:
			b = b * Basis(Vector3.BACK, PI) * Basis(Vector3.RIGHT, PI)
		(l[0] as Node3D).transform = Transform3D(b, Vector3((l[1] as Vector3).x * side, (l[1] as Vector3).y, (l[1] as Vector3).z))
