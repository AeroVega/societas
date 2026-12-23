# The winds and the ocean currents as lines on the globe (Reimagine Part One):
# ribbons traced through the simulation's own fields (SimCore.flow_lines), so
# they bend with the flow, part around land and thin out where it is slack.
# Shown with the Winds and Ocean currents layers. The lines are traced on a
# worker; a new set fades in over the old one as the climate changes.
extends Node3D

const REFRESH_MS := 1400
const FADE_S := 0.7
# How far apart the lines run (km), by the camera's distance from the surface in planet radii.
const SPACING := [[0.16, 120.0], [0.45, 190.0], [1.0, 300.0], [1.0e9, 430.0]]

var main: Node
var kind := -1          # 0 the winds, 1 the currents, -1 nothing shown
var lines := 0          # in the set shown (tests and tours)
var _now: MeshInstance3D
var _before: MeshInstance3D
var _task := -1
var _made: Dictionary = {}
var _made_kind := -1
var _made_spacing := 0.0
var _key := -1
var _spacing := 0.0
var _asked_ms := -100000
var _fade := 1.0
var _origin := Vector3.ZERO


func setup(main_node: Node) -> void:
	main = main_node
	_now = _instance("Lines")
	_before = _instance("LinesBefore")


func _instance(node_name: String) -> MeshInstance3D:
	var m := ShaderMaterial.new()
	m.shader = load("res://assets/shaders/flow_line.gdshader")
	m.render_priority = 2
	var mi := MeshInstance3D.new()
	mi.name = node_name
	mi.material_override = m
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	mi.visible = false
	add_child(mi)
	return mi


func _exit_tree() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func busy() -> bool:
	return kind >= 0 and (_task >= 0 or _fade < 1.0 or _now.mesh == null)


func _wanted_spacing() -> float:
	var up: float = main.rig.eye().length() - 1.0
	for s in SPACING:
		if up < s[0]:
			return s[1]
	return SPACING[-1][1]


func advance(delta: float, flow_time: float, reduced: bool) -> void:
	var want := -1
	if main.state.get("has_planet", false):
		want = 0 if main.globe.overlay == Globe.WINDS else (1 if main.globe.overlay == Globe.CURRENTS else -1)
	if want != kind:
		kind = want
		_key = -1
		_now.visible = false
		_before.visible = false
		_now.mesh = null
	if _task >= 0 and WorkerThreadPool.is_task_completed(_task):
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		_take()
	if kind < 0:
		return
	var key: int = main.sim.get_texture_ad_key()
	var spacing := _wanted_spacing()
	var now_ms := Time.get_ticks_msec()
	var stale: bool = key != _key or key == 0 or spacing != _spacing
	if _task < 0 and stale and (now_ms - _asked_ms >= REFRESH_MS or _now.mesh == null or spacing != _spacing):
		_asked_ms = now_ms
		_key = key
		_spacing = spacing
		_made_kind = kind
		_made_spacing = spacing
		var sim: RefCounted = main.sim
		var k := kind
		# The winds run over the drawn mountains' feet; the currents lie on the sea.
		var height := 0.006 if k == 0 else 0.0015
		_task = WorkerThreadPool.add_task(func(): _made = sim.flow_lines(k, spacing, height), false, "flow lines")
	if _fade < 1.0:
		_fade = minf(1.0, _fade + delta / FADE_S)
		if _fade >= 1.0:
			_before.visible = false
			_before.mesh = null
	for mi in [_now, _before]:
		var m: ShaderMaterial = mi.material_override
		m.set_shader_parameter("flow_time", flow_time)
		m.set_shader_parameter("drift", 0.0 if reduced else 1.0)
		m.set_shader_parameter("sea", kind == 1)
		m.set_shader_parameter("shown", smoothstep(0.0, 1.0, _fade) if mi == _now else 1.0 - smoothstep(0.0, 1.0, _fade))


func _take() -> void:
	if _made_kind != kind or not _made.has("arrays"):
		_made = {}
		return
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, _made["arrays"])
	lines = int(_made.get("lines", 0))
	_made = {}
	_before.mesh = _now.mesh
	_before.visible = _before.mesh != null
	_now.mesh = mesh
	_now.visible = true
	_fade = 0.0
