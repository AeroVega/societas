# One of the first people (life_scenes/life_makers.gd): the maker, the learner, the watcher, the gatherer
# or the pointer, moved from the pose they were built in. The maker's is the moment stone meets stone. The models are
# assets/art/src/early_people.py's.
class_name LifePeople
extends LifeBones

const BEAT := 5.2                     # three blows and a look at the edge
const BLOWS := [0.9, 1.75, 2.6]
const STRUCK := Vector3(0.008, 0.625, -0.377)      # where the stones meet, in the maker's space

var who := ""


func _init(what: String, scene: PackedScene, skin: Material, stone: Material, at: Vector3, turn: float) -> void:
	super(scene)
	who = what
	it.transform = Transform3D(Basis(Vector3.UP, turn), at)
	for m: MeshInstance3D in it.find_children("*", "MeshInstance3D", true, false):
		var body := m.name.ends_with("Body")
		m.visible = body or m.name.ends_with("Seat")
		m.material_override = skin if body else stone
		m.extra_cull_margin = 0.4 if body else 0.0


# How high the hammer is held `s` seconds in, 0 on the stone to 1; and how many blows have fallen.
static func lifted(s: float) -> Vector2:
	var beat := fmod(s, BEAT)
	var up := 0.0
	var fallen := int(s / BEAT) * BLOWS.size()
	for b: float in BLOWS:
		if beat >= b:
			fallen += 1
		if beat >= b - 0.62 and beat < b:
			up = smoothstep(b - 0.62, b - 0.16, beat) if beat < b - 0.13 else pow((b - beat) / 0.13, 0.7)
	return Vector2(up, fallen)


func move(s: float) -> void:
	var breath := sin(s * 1.5 + it.position.x * 3.0)
	_bend("Ribs", 0.008 * breath)
	_bend("Chest", 0.010 * breath)
	_bend("Neck", -0.016 * breath)
	match who:
		"maker": _strike(s)
		"learner": _learn(s)
		"watcher": _watch(s)
		"gatherer": _gather(s)
		"pointer": _point(s)
	_lay()


# Turned so that what the bone holds, out along it, goes up toward the shoulder.
func _raise(bone: String, hand: String, by: float) -> Basis:
	var out: Vector3 = (_rest[hand] as Transform3D).origin - (_rest[bone] as Transform3D).origin
	return Basis(out.cross(Vector3.UP).normalized(), by)


func _strike(s: float) -> void:
	var up := lifted(s).x
	var beat := fmod(s, BEAT)
	# Between the blows and the next three: the edge is turned to the light and looked at.
	var look := smoothstep(2.95, 3.6, beat) * (1.0 - smoothstep(4.45, 5.0, beat))
	_turn["R_Arm"] = _raise("R_Arm", "R_Fore", 0.16 * up)
	_turn["R_Fore"] = _raise("R_Fore", "R_Hand", 0.40 * up + 0.16 * look)
	_turn["R_Hand"] = _raise("R_Hand", "R_middle1", 0.30 * up)
	_bend("R_Collar", 0.0, 0.0, 0.05 * up)
	_turn["L_Fore"] = _raise("L_Fore", "L_Hand", 0.26 * look)
	_turn["L_Hand"] = Basis(Vector3(-0.8, 0.0, -0.6), 0.55 * look)
	_bend("Waist", -0.012 * up)
	_bend("Head", 0.05 * up - 0.05 * look, 0.10 * look, 0.10 * look)


# The eyes follow the stone, and now and then go up to the face.
func _learn(s: float) -> void:
	var up := lifted(s).x
	var beat := fmod(s + BEAT, BEAT * 2.0)
	var face := smoothstep(3.0, 3.5, beat) * (1.0 - smoothstep(4.6, 5.1, beat))
	_bend("Waist", -0.05 * (1.0 - face) * smoothstep(-0.4, 0.6, sin(s * 0.5)))
	_bend("Neck", 0.03 * up + 0.10 * face, 0.14 + 0.14 * face + 0.03 * sin(s * 0.63))
	_bend("Head", 0.04 * up + 0.16 * face, 0.20 + 0.16 * face + 0.05 * sin(s * 0.41), 0.05 * sin(s * 0.37 + 1.0))


# Looking slowly along the land.
func _watch(s: float) -> void:
	var over := sin(s * 0.23 + 0.4)
	_bend("Waist", 0.0, 0.02 * over, 0.006 * sin(s * 0.5))
	_bend("Neck", 0.0, 0.12 * over)
	_bend("Head", 0.02 * sin(s * 0.31), 0.16 * over)


# The stick turned over what lies before her, a stir and a rest; now and then she looks up at the others.
func _gather(s: float) -> void:
	var beat := fmod(s + 1.0, 7.4)
	var stir := smoothstep(0.0, 0.8, beat) * (1.0 - smoothstep(3.6, 4.6, beat))
	var up := smoothstep(5.0, 5.7, beat) * (1.0 - smoothstep(6.7, 7.4, beat))
	var round_it := Vector2(sin(s * 2.3), cos(s * 2.3)) * stir
	_turn["R_Arm"] = Basis.from_euler(Vector3(0.045 * round_it.x, 0.055 * round_it.y, 0.0))
	_turn["R_Fore"] = Basis.from_euler(Vector3(0.050 * round_it.y, 0.070 * round_it.x, 0.0))
	_bend("Waist", -0.030 * stir + 0.035 * up, 0.012 * round_it.y)
	_bend("Neck", 0.16 * up, 0.10 * up)
	_bend("Head", 0.24 * up + 0.02 * round_it.x, 0.22 * up, 0.03 * sin(s * 0.7))


# "There": the arm goes a little way along what it shows, the eyes with it, and then to the other's face.
func _point(s: float) -> void:
	var along := sin(s * 0.42)
	var beat := fmod(s + 2.0, 9.0)
	var face := smoothstep(5.2, 5.9, beat) * (1.0 - smoothstep(7.6, 8.4, beat))
	_turn["R_Arm"] = Basis.from_euler(Vector3(0.020 * sin(s * 0.9) - 0.10 * face, 0.10 * along, 0.0))
	_turn["R_Fore"] = Basis.from_euler(Vector3(-0.16 * face, 0.05 * along, 0.0))
	_bend("Waist", 0.0, 0.03 * along)
	_bend("Neck", 0.0, 0.06 * along + 0.22 * face)
	_bend("Head", 0.02 * sin(s * 0.31), 0.08 * along + 0.42 * face)
