# One grazer of the hard age (life_stage.gd): its skeleton, posed by hand every frame. It walks in on
# feet that stay where they are set down, stands, shifts, puts its head down to the grass and lifts it to
# look; ears and tail have their own small business. The model is assets/art/src/early_animals.py's, or
# the shaggy beast of the cold ages (early_beasts.py), which stands on the same bones.
class_name LifeGrazer
extends LifeBones

const SPEED := 0.95                   # metres a second, for one of full size
const STRIDE := 0.90                  # from one print of a foot to its next
const DUTY := 0.64                    # the share of a stride a foot stands
const LEAD := 0.04                    # its hind feet are set down this much further forward as it walks
const STOP := 0.06                    # it stands this much of a stride short, where no foot is left far behind
# Walking, each hind foot is followed by the fore foot of its side.
const GRAZE := [-1.50, -0.56, -0.16, 1.15, 0.100]
const NUZZLE := [-0.62, -0.42, -0.22, 0.52, 0.060]      # with a head that hangs low already
const LEGS := [["Fore", "_L", 0.25], ["Fore", "_R", 0.75], ["Hind", "_L", 0.0], ["Hind", "_R", 0.5]]

var stop := 0.0            # where it comes to stand (x), on what line (z), from how far
var line := 0.0
var way := 9.0
var size := 1.0
var phase := 0.0
var young := false
var going := 0.0           # metres a second for one that does not stop (LifeGrazer.pass_by)
var bows := GRAZE          # how it lowers its head: the neck's three bones, the head, and the whole of it
var heavy := 0.0           # 1 for a beast that rolls as it goes

var _legs := []
var _down := 0.0
var _shift := 0.0


func _init(scene: PackedScene, coat: Material, plan: Dictionary) -> void:
	super(scene)
	stop = plan["x"]
	line = plan["z"]
	way = plan["way"]
	size = plan["size"]
	phase = plan["phase"]
	young = plan.get("young", false)
	going = plan.get("going", 0.0)
	bows = plan.get("bows", GRAZE)
	heavy = plan.get("heavy", 0.0)
	for m: MeshInstance3D in it.find_children("*", "MeshInstance3D", true, false):
		m.material_override = coat
		m.set_instance_shader_parameter("own", Color(fposmod(phase * 0.37, 1.0), fposmod(phase * 1.7, 1.0), fposmod(phase * 2.9, 1.0), fposmod(phase * 0.9, 1.0)))
		m.extra_cull_margin = 0.6
		if m.name.begins_with("Horns"):
			m.visible = plan.get("horned", false)
	for l in LEGS:
		var fore: bool = l[0] == "Fore"
		var names := (["Blade", "Fore", "ForeCannon", "ForeHoof"] if fore else ["Thigh", "Gaskin", "HindCannon", "HindHoof"]).map(func(n): return n + l[1])
		var at := names.map(func(n): return (_rest[n] as Transform3D).origin)
		_legs.append({"names": names, "at": at, "phase": l[2], "fore": fore})
	if young:
		# A young one: its head larger for its size, and shorter in the face.
		_grow("Head", Vector3(1.24, 1.04, 1.24))


func _grow(bone: String, by: Vector3) -> void:
	bones.set_bone_pose_scale(_of[bone], by)


# How far it has still to go, `s` seconds in.
func _left(s: float) -> float:
	if going > 0.0:
		return way - s * going
	return way * pow(1.0 - clampf(s / (way / (SPEED * size) * 1.25), 0.0, 1.0), 1.6)


# How briskly it goes with that far to go, 0 to 1.
func _pace(left: float) -> float:
	return clampf(1.6 * pow(left / way, 0.375), 0.0, 1.0) if going <= 0.0 else 1.0


# Where it is on its way with so far to go, on level ground: it heads along its path, and turns a
# little aside over its last steps.
func _there(left: float) -> Transform3D:
	var x := stop + left
	var bearing := x * 0.5 + phase
	var aside := sin(phase * 3.1) * 0.40 * (1.0 - smoothstep(0.0, 0.7, _pace(left)))
	return Transform3D(Basis(Vector3.UP, PI * 0.5 - atan(0.175 * cos(bearing)) + aside).scaled(Vector3.ONE * size), Vector3(x, 0.0, line + 0.35 * sin(bearing)))


func move(s: float, delta: float, rise: Callable) -> void:
	var left := _left(s)
	var pace := _pace(left)
	var here := _there(left)
	here.origin.y = rise.call(here.origin.x, here.origin.z)
	it.transform = here
	var back := here.affine_inverse()
	# The ground under its fore and hind feet pitches the whole of it.
	var a: Vector3 = here * Vector3(0, 0, -0.35)
	var b: Vector3 = here * Vector3(0, 0, 0.38)
	var slope: float = atan2(rise.call(a.x, a.z) - rise.call(b.x, b.z), 0.73 * size)
	var step := -left / (STRIDE * size) - STOP

	# The head: up on the way, then down by turns; one or two always watch.
	var turn := sin(s * 0.21 + phase * 2.3)
	var want := (1.0 - smoothstep(0.0, 0.2, pace)) * smoothstep(-0.25, 0.15, turn)
	_down = move_toward(_down, want, delta * 0.42)
	var bow := smoothstep(0.0, 1.0, _down)
	var nod := 0.035 * pace * sin(step * TAU * 2.0 + 0.6)
	var look := (1.0 - bow) * (1.0 - 0.6 * pace)
	var side := look * 0.42 * sin(s * 0.33 + phase * 5.0) * smoothstep(0.2, 0.7, absf(sin(s * 0.17 + phase)))
	var crop := bow * 0.05 * sin(s * 4.6 + phase) * smoothstep(-0.3, 0.2, sin(s * 0.8 + phase * 2.0))
	_shift = 0.012 * sin(s * 0.31 + phase * 1.3) * (1.0 - pace)
	var drop: float = bows[4] * bow
	_bend("Trunk", slope * 0.8 - 0.020 * bow, 0.02 * pace * sin(step * TAU), (0.018 + 0.030 * heavy) * pace * sin(step * TAU + 0.5) + _shift * 1.5)
	_bend("Hips", 0.012 * pace * sin(step * TAU * 2.0), 0.035 * pace * sin(step * TAU))
	_bend("Chest", -0.20 * bow, -0.03 * pace * sin(step * TAU))
	_bend("Neck1", bows[0] * bow - 0.14 * pace + nod, side * 0.30)
	_bend("Neck2", bows[1] * bow - 0.04 * pace + nod * 0.5, side * 0.30)
	_bend("Neck3", bows[2] * bow + 0.06 * pace + crop * 0.5, side * 0.25 + 0.10 * bow * sin(s * 0.43 + phase))
	_bend("Head", bows[3] * bow + 0.10 * pace - nod + crop, side * 0.35, side * 0.12)
	_bend("Jaw", -0.07 * (0.5 + 0.5 * sin(s * 7.0 + phase)) * smoothstep(0.1, 0.5, sin(s * 0.5 + phase * 3.0)))
	for e in [-1.0, 1.0]:
		var flick := pow(maxf(sin(s * 1.3 + phase * 4.0 + e * 1.9), 0.0), 24.0)
		_bend("Ear_L" if e < 0.0 else "Ear_R", 0.25 * sin(s * 0.41 + phase + e) + 0.3 * bow, e * (-0.25 * sin(s * 0.53 + phase * 2.0 + e) - 0.7 * flick), 0.0)
	var swish := pow(maxf(sin(s * 0.7 + phase * 3.0), 0.0), 6.0) * sin(s * 9.0)
	_bend("Tail1", 0.10 * pace, 0.0, 0.5 * swish)
	_bend("Tail2", 0.05, 0.0, 0.6 * swish)

	var body := Transform3D(_turn["Trunk"], Vector3(_shift, -0.010 - drop + 0.010 * pace * cos(step * TAU * 2.0), 0.0))
	bones.set_bone_pose_position(_of["Trunk"], bones.get_bone_rest(_of["Trunk"]).origin + body.origin)
	var hub: Vector3 = (_rest["Trunk"] as Transform3D).origin
	for l in _legs:
		_step_leg(l, step, pace, body, hub, back, rise)
	_lay()


# One leg: its foot on the ground or on its way to the next print, and the bones above laid to reach it.
func _step_leg(l: Dictionary, step: float, pace: float, body: Transform3D, hub: Vector3, back: Transform3D, rise: Callable) -> void:
	var fore: bool = l["fore"]
	var at: Array = l["at"]
	var names: Array = l["names"]
	var hoof: Vector3 = at[3]
	# A stride begins as the foot is set down. The last one is cut short, so that all four stand when it does.
	var stride := floorf(step + float(l["phase"]))
	var p := step + float(l["phase"]) - stride
	var up := 0.0
	var swing := 0.0
	var ground := _print(stride, l)
	if p >= DUTY:
		var lifted := stride + DUTY - float(l["phase"])
		var u := (step - lifted) / (minf(lifted + 1.0 - DUTY, -STOP) - lifted) if lifted < -STOP else 1.0
		ground = ground.lerp(_print(stride + 1.0, l), smoothstep(0.0, 1.0, u))
		swing = sin(u * PI)
		up = swing * (0.085 if fore else 0.070)
		p = lerpf(DUTY, 1.0, u)
	ground.y = rise.call(ground.x, ground.z)
	var foot := back * ground
	var ahead := hoof.z - foot.z           # of where it stands at rest
	var high := foot.y
	var settle := smoothstep(0.0, 0.5, pace)
	var late := smoothstep(DUTY * 0.72, DUTY, p) * (1.0 if p < DUTY else 0.0) * settle      # rolling over the toe
	# The fetlock, in the model's space; the hoof folds back under it as it is lifted.
	var fold := (1.05 if fore else 0.85) * swing + 0.45 * late
	var fetlock := Vector3(foot.x, hoof.y + high + up + 0.045 * late + 0.012 * swing, foot.z - 0.012 * late)
	# The body carries the top of the leg.
	var top: Vector3 = body * (at[0] - hub) + hub
	var parent := "Chest" if fore else "Hips"
	var carried: Basis = body.basis * (_turn[parent] as Basis)
	# The cannon bone's lean: with the swing of the leg, folded up under it in the air.
	var rest_cannon: Vector3 = at[2] - at[3]
	var lean := ahead * (0.85 if fore or ahead < 0.0 else 0.55)
	lean += (-0.95 if fore else -0.75) * swing * (1.0 - smoothstep(0.55, 1.0, (p - DUTY) / (1.0 - DUTY)))
	lean += -0.30 * late
	var joint := fetlock + Basis(Vector3.RIGHT, lean) * rest_cannon
	# The two long bones above, in the plane of the leg.
	var l1: float = (at[1] - at[0]).length()
	var l2: float = (at[2] - at[1]).length()
	var to := joint - top
	var far := clampf(to.length(), absf(l1 - l2) + 0.01, l1 + l2 - 0.002)
	var bend := acos(clampf((l1 * l1 + far * far - l2 * l2) / (2.0 * l1 * far), -1.0, 1.0))
	# The elbow points back, the stifle forward (-z is forward, and a positive turn about x swings a leg
	# that way). The shoulder blade and the upper arm go as one.
	var aim := to.normalized()
	var knee := top + Basis(Vector3.RIGHT, -bend if fore else bend) * aim * l1
	var end := top + aim * far
	var t0 := _swing_of(at[1] - at[0], knee - top)
	var t1 := _swing_of(at[2] - at[1], end - knee)
	var t2 := _swing_of(rest_cannon, end - fetlock)
	_turn[names[0]] = carried.inverse() * t0
	_turn[names[1]] = t0.inverse() * t1
	_turn[names[2]] = t1.inverse() * t2
	_turn[names[3]] = t2.inverse() * Basis(Vector3.RIGHT, -fold)


# Where a foot stands through one of its strides: under the leg as the body passes over it, halfway
# through its time on the ground. The last print of each is where it stands at rest.
func _print(stride: float, l: Dictionary) -> Vector3:
	var left := float(l["phase"]) - stride - DUTY * 0.5 - STOP
	left = 0.0 if left < 0.2 else left * STRIDE * size
	var hoof: Vector3 = l["at"][3]
	return _there(left) * Vector3(hoof.x, 0.0, hoof.z - (0.0 if l["fore"] or left == 0.0 else LEAD))


# The turn that brings one direction to another.
static func _swing_of(a: Vector3, b: Vector3) -> Basis:
	return Basis(Quaternion(a.normalized(), b.normalized()))
