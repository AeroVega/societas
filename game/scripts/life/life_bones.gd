# A creature of the close views with a skeleton that is posed by hand every frame (life_grazer.gd,
# life_people.gd). Bones are turned in the axes of the whole model, whatever way they point.
class_name LifeBones
extends RefCounted

var it: Node3D
var bones: Skeleton3D

var _rest := {}            # bone -> its rest in the model's space
var _turn := {}            # bone -> how it is turned now, in the model's axes, from its parent's
var _of := {}              # bone -> index


func _init(scene: PackedScene) -> void:
	it = scene.instantiate()
	bones = it.find_children("*", "Skeleton3D", true, false)[0]
	for i in bones.get_bone_count():
		_of[bones.get_bone_name(i)] = i
		_rest[bones.get_bone_name(i)] = bones.get_bone_global_rest(i)


# Turned about the model's own x (nodding), y and z axes.
func _bend(bone: String, x: float, y := 0.0, z := 0.0) -> void:
	_turn[bone] = Basis.from_euler(Vector3(x, y, z))


func _lay() -> void:
	for bone: String in _turn:
		var i: int = _of[bone]
		var g: Basis = (_rest[bone] as Transform3D).basis.orthonormalized()
		bones.set_bone_pose_rotation(i, (bones.get_bone_rest(i).basis.orthonormalized() * (g.inverse() * (_turn[bone] as Basis) * g)).get_rotation_quaternion())
