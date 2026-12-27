# The rain between the camera and the land (assets/shaders/rain.gdshader): two boxes of falling streaks,
# one twice as wide as the other, that trade places as the view comes nearer. The boxes are fixed to the
# land, not to the screen. Air_view.gd says how hard it rains where the camera looks.
class_name RainView
extends Node3D

const DROPS := [4000, 7000, 11000]    # in each box, by graphics preset
const REACH := 1.1                   # how wide the boxes are for each unit of the view's distance
const LEAN := Vector2(0.34, 0.11)    # along the air frame's x and z, for each unit fallen
const FALL_BOXES_S := 0.62           # how many boxes a drop falls through in a second
const TOP_KM := Vector2(2.6, 5.0)    # over the camera's height: above the cloud nothing falls past it

var _boxes: Array[MultiMeshInstance3D] = []
var _at := PackedFloat64Array([0.0, 0.0, 0.0])      # the camera over the land (km), east, up, north
var _eye := PackedFloat64Array()
var _fallen := 0.0
var _carried := Vector2.ZERO          # how far the wind has taken the drops, in boxes
var _count := 0


func _init() -> void:
	name = "Rain"
	var quad := QuadMesh.new()
	for i in 2:
		var node := MultiMeshInstance3D.new()
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.mesh = quad
		node.multimesh = mm
		var mat := ShaderMaterial.new()
		mat.shader = load("res://assets/shaders/rain.gdshader")
		node.material_override = mat
		node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		node.extra_cull_margin = 16384.0
		add_child(node)
		_boxes.append(node)
	visible = false


# `east`, `up`: the air frame. `rain`: how hard, 0..1. `light`: what the drops catch. `lean`: the way the
# wind carries them along the air frame's x and z, for each unit they fall. `gale`: how hard it blows, 0..1:
# the streaks grow long and come in gusts.
func update(rig: CameraRig, km: float, east: Vector3, up: Vector3, rain: float, light: Color, delta: float, lean := LEAN, gale := 0.0) -> void:
	var north := up.cross(east)
	_carry(rig, km, east, up, north)
	_fallen += delta * FALL_BOXES_S
	_carried += lean * delta * FALL_BOXES_S    # added up, so that a turn of the wind does not jump the drops
	var height := (rig.eye().length() - rig._pivot_shown) * km
	var on := rain * (1.0 - smoothstep(TOP_KM.x, TOP_KM.y, height))
	visible = on > 0.01
	if not visible:
		return
	var want: int = DROPS[GraphicsQuality.level()]
	if want != _count:
		_count = want
		for b in _boxes:
			b.multimesh.instance_count = want
			for i in want:
				b.multimesh.set_instance_transform(i, Transform3D.IDENTITY)
	var octave := log(maxf(rig.dist * km * REACH, 0.05)) / log(2.0)
	var low := floorf(octave)
	var between := octave - low
	var way := -rig.camera.global_transform.basis.z * 0.44
	var ahead := Vector3(way.dot(east), way.dot(up), -way.dot(north))
	for i in 2:
		var side := pow(2.0, low + i)
		var b := _boxes[int(low + i) & 1]      # a box keeps its node as its share of the view changes
		var share := (1.0 - between) if i == 0 else between
		b.global_transform = rig.about_eye(Basis(east, up, -north).scaled_local(Vector3.ONE / km))
		b.visible = share > 0.01
		var mat := b.material_override as ShaderMaterial
		mat.set_shader_parameter("shift", Vector3(fposmod(_at[0] / side + ahead.x, 1.0), fposmod(_at[1] / side + ahead.y, 1.0), fposmod(-_at[2] / side + ahead.z, 1.0)))
		mat.set_shader_parameter("ahead", ahead)
		mat.set_shader_parameter("box_km", side)
		mat.set_shader_parameter("falls", _fallen)
		mat.set_shader_parameter("lean", Vector3(lean.x, 0.0, -lean.y))
		mat.set_shader_parameter("carried", Vector3(_carried.x, 0.0, -_carried.y))
		mat.set_shader_parameter("shown", smoothstep(0.05, 0.40, on) * sqrt(share) * 0.34)
		mat.set_shader_parameter("hard", on)
		mat.set_shader_parameter("gale", gale)
		mat.set_shader_parameter("tint", light)


# In doubles: a float32 place on the planet is good to 0.4 m, and the drops would shake.
func _carry(rig: CameraRig, km: float, east: Vector3, up: Vector3, north: Vector3) -> void:
	var now := rig.eye_exact()
	if not _eye.is_empty():
		var s := [now[0] - _eye[0], now[1] - _eye[1], now[2] - _eye[2]]
		var k := 0
		for axis: Vector3 in [east, up, north]:
			_at[k] += (s[0] * axis.x + s[1] * axis.y + s[2] * axis.z) * km
			k += 1
	_eye = now
