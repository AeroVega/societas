class_name IndustryView
extends Node3D
# Lines and steamers (the technology web's eighth phase): the way each line runs, the trains on it, and the
# steamers on the crossings they serve. All of it is read from the simulation (get_industry_lines): where
# nothing is laid there is nothing to draw. A line that is not running keeps its rails and has no train.

const M := 0.001                      # a metre, in kilometres
const STEP_KM := 0.6                  # the drawn way is laid on the land this finely
const RUNNING := Color(0.20, 0.17, 0.16, 0.95)
const IDLE := Color(0.55, 0.47, 0.40, 0.7)
const WAGONS := 3
const COUPLING_M := 5.0
const REFRESH_MS := 3000

var main: Node
var view: Node
var _ways: Array = []                 # {points: PackedVector3Array, lengths: PackedFloat32Array, sea, running}
var _meshes := {}                     # model name -> MultiMeshInstance3D
var _lines: MeshInstance3D
var _idle_lines: MeshInstance3D
var _key := ""
var _asked_ms := -REFRESH_MS
var _phase := 0.0


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "Industry"
	for model in ["locomotive", "wagon", "steamer"]:
		var inst := MultiMeshInstance3D.new()
		inst.name = model.capitalize()
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.use_custom_data = true
		mm.mesh = SceneryAssets.mesh("manufacture/%s/LOD0" % model)
		inst.multimesh = mm
		inst.material_override = SceneryAssets.material(main, 5)
		add_child(inst)
		_meshes[model] = inst
	_lines = _line_node("Rails", RUNNING)
	_idle_lines = _line_node("RailsIdle", IDLE)


func _line_node(node_name: String, _colour: Color) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.name = node_name
	node.material_override = TradeView.line_material(3)
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(node)
	return node


func clear() -> void:
	_ways.clear()
	_key = ""
	_asked_ms = -REFRESH_MS
	_lines.mesh = null
	_idle_lines.mesh = null
	for inst: MultiMeshInstance3D in _meshes.values():
		inst.multimesh.instance_count = 0


func _refresh() -> void:
	var found: Array = main.sim.get_industry_lines()
	var key := "%d|" % found.size()
	for l: Dictionary in found:
		key += "%d-%d%s%s;" % [l["a"], l["b"], "r" if l["running"] else "i", "s" if l["sea"] else "l"]
	key += "%s|%s" % [view._exaggeration(), main.state.get("grid_generation", 0)]
	if key == _key:
		return
	_key = key
	_ways.clear()
	var planet_km: float = view._planet_km()
	var exaggeration: float = view._exaggeration()
	var known: Array = view._known()
	var sea_r: float = 1.0 + float(main.state.get("params", {}).get("ocean_level_m", 0.0)) * exaggeration / (planet_km * 1000.0)
	for l: Dictionary in found:
		var cells: PackedVector3Array = l["path"]
		var dirs := PackedVector3Array([cells[0]])
		for i in range(1, cells.size()):
			var n := clampi(ceili(cells[i - 1].angle_to(cells[i]) * planet_km / STEP_KM), 1, 96)
			for k in range(1, n + 1):
				dirs.append(cells[i - 1].slerp(cells[i], float(k) / n))
		var points := PackedVector3Array()
		if l["sea"]:
			for d in dirs:
				points.append(d * sea_r)
		else:
			points = main.sim.land_samples(known[0], known[1], dirs, exaggeration)[0]
		var lengths := PackedFloat32Array([0.0])
		for i in range(1, points.size()):
			lengths.append(lengths[i - 1] + points[i - 1].distance_to(points[i]) * planet_km)
		_ways.append({"points": points, "lengths": lengths, "sea": l["sea"], "running": l["running"]})
	var lift: float = 14.0 * exaggeration / (planet_km * 1000.0)
	_lines.mesh = _ribbon(true, RUNNING, lift)
	_idle_lines.mesh = _ribbon(false, IDLE, lift)


func _ribbon(running: bool, colour: Color, lift: float) -> ArrayMesh:
	var mesh: ArrayMesh = null
	for way: Dictionary in _ways:
		if way["sea"] or way["running"] != running:
			continue
		var one := TradeView.lit_line(way["points"], colour, lift)
		if one == null or one.get_surface_count() == 0:
			continue
		if mesh == null:
			mesh = ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, one.surface_get_arrays(0))
	return mesh


# Where a train is, `km` along its way: [position, forward].
func _at(way: Dictionary, km: float) -> Array:
	var points: PackedVector3Array = way["points"]
	var lengths: PackedFloat32Array = way["lengths"]
	var i := clampi(lengths.bsearch(km), 1, points.size() - 1)
	var span := maxf(lengths[i] - lengths[i - 1], 0.000001)
	var p := points[i - 1].lerp(points[i], clampf((km - lengths[i - 1]) / span, 0.0, 1.0))
	return [p, (points[i] - points[i - 1]).normalized()]


func _process(delta: float) -> void:
	if view == null:
		return
	visible = view.visible and view.zoom_band() != 2
	if not visible:
		return
	var now := Time.get_ticks_msec()
	if now - _asked_ms >= REFRESH_MS:
		_asked_ms = now
		_refresh()
	if not main.state.get("paused", true) and not UiMotion.reduced():
		_phase += minf(delta, 0.1)
	var planet_km: float = view._planet_km()
	var unit := M / planet_km
	var anchor: Vector3 = main.rig.world_origin
	var placed := {"locomotive": [], "wagon": [], "steamer": []}
	for w in _ways.size():
		var way: Dictionary = _ways[w]
		var total: float = way["lengths"][way["lengths"].size() - 1]
		if total <= 0.0 or not way["running"]:
			continue
		var sea: bool = way["sea"]
		# Out and back: a train or a ship makes the crossing in about half a minute, whatever its length.
		var t := fmod(_phase / 30.0 + 0.37 * w, 2.0)
		var along := (t if t <= 1.0 else 2.0 - t) * total
		var toward := 1.0 if t <= 1.0 else -1.0
		var cars := 1 if sea else 1 + WAGONS
		for k in cars:
			var km := clampf(along - toward * k * COUPLING_M * M, 0.0, total)
			var here := _at(way, km)
			var up: Vector3 = (here[0] as Vector3).normalized()
			var forward: Vector3 = (here[1] as Vector3) * toward
			var side := forward.cross(up).normalized()
			var basis := Basis(up.cross(side).normalized(), up, side).scaled_local(Vector3.ONE * unit)
			var model := "steamer" if sea else ("locomotive" if k == 0 else "wagon")
			var flags := 1024.0 if model != "wagon" else 0.0   # PlacesView.SMOKE
			placed[model].append([Transform3D(basis, (here[0] as Vector3) - anchor), Color(-1.0, 8.0, fmod(0.618 * w, 1.0), flags)])
	for model: String in placed:
		var inst: MultiMeshInstance3D = _meshes[model]
		var list: Array = placed[model]
		inst.position = anchor
		if inst.multimesh.instance_count != list.size():
			inst.multimesh.instance_count = list.size()
		for i in list.size():
			inst.multimesh.set_instance_transform(i, list[i][0])
			inst.multimesh.set_instance_custom_data(i, list[i][1])
