# The people on the land (sprint 6): their settlements, the known land's
# rivers in the close-up view, and rings where trouble is coming. Everything
# drawn here comes from the snapshot; this only places and colours it.
#
# - Settlements: one marker a group, sized by its people, warm when fed,
#   orange when the year ahead looks thin, red when they are hungry; pale
#   for bands of foragers.
# - Rivers: ribbons along the drainage's courses, wider for bigger rivers,
#   pale and thin when low, broad and muddy when high.
# - Rings: amber where a warning stands, red where hunger has begun, and,
#   while a weather tool is armed, where its moved moisture would go.
class_name SocietyView
extends Node3D

const RIVER_LIFT_M := 120.0      # ribbons sit this far above the detailed ground
const SMOOTHING := 3             # Chaikin passes on each river's course
const DRAWN_KM3 := 4.0           # rivers smaller than this (a normal year's flow) are not drawn
# Presentation (logged): the drainage runs cell to cell, about 28 km apart,
# so a course is straight between cells. Drawn rivers wander about it, more
# for bigger rivers, by a fixed pattern along each course.
const MEANDER_KM := 5.0
const MEANDER_WAVE_KM := 70.0

var main: Node
var _settlements: MultiMeshInstance3D
var _rivers: MeshInstance3D
var _river_geometry_key := ""
var _river_colour_key := ""
var _courses: Array = []         # [{points: PackedVector3Array (on the surface), flow, ratios: PackedFloat32Array}]
var _settle_key := ""
var _river_ms := 0


func setup(main_node: Node) -> void:
	main = main_node
	_settlements = MultiMeshInstance3D.new()
	_settlements.name = "Settlements"
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var mesh := CylinderMesh.new()
	mesh.top_radius = 0.8
	mesh.bottom_radius = 1.0
	mesh.height = 0.6
	mesh.radial_segments = 10
	mesh.rings = 1
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	mesh.material = mat
	mm.mesh = mesh
	_settlements.multimesh = mm
	_settlements.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_settlements.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_settlements)
	_rivers = MeshInstance3D.new()
	_rivers.name = "Rivers"
	var rmat := StandardMaterial3D.new()
	rmat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	rmat.vertex_color_use_as_albedo = true
	rmat.vertex_color_is_srgb = true
	rmat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_rivers.material_override = rmat
	_rivers.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_rivers.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_rivers)


func clear() -> void:
	_settlements.multimesh.instance_count = 0
	_rivers.mesh = null
	_courses.clear()
	_river_geometry_key = ""
	_river_colour_key = ""
	_settle_key = ""
	main.globe.set_marks([])


# The close-up patch's centre and reach: points placed on it match its detail.
func _known() -> Array:
	var sp: Dictionary = main.state.get("species", {})
	return [sp.get("direction", Vector3.UP), main.region_view.radius_km]


func _exaggeration() -> float:
	return main.globe.exaggeration_now


# Called with every snapshot.
func sync(state: Dictionary) -> void:
	if not state.get("locked", false) or (main.film and main.film.playing):
		visible = false
		return
	visible = true
	_sync_settlements(state)
	_sync_rivers()


func _process(_delta: float) -> void:
	if not visible:
		return
	_sync_marks()


# --- Settlements ----------------------------------------------------------------------

func _sync_settlements(state: Dictionary) -> void:
	var groups: Array = state.get("society", {}).get("groups", [])
	var close: bool = main.region_view.active
	var key := "%d|%s|%.3f|%d" % [state.get("tick", 0), str(close), _exaggeration(), groups.size()]
	if key == _settle_key:
		return
	_settle_key = key
	var known: Array = _known()
	var dirs := PackedVector3Array()
	for g in groups:
		dirs.append(g["direction"])
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	var mm := _settlements.multimesh
	mm.instance_count = groups.size()
	var planet_km: float = state.get("params", {}).get("radius_km", 6371.0)
	for i in groups.size():
		var g: Dictionary = groups[i]
		var people: float = g["population"]
		# Size by the people, on a log scale: a band is a speck, a crowded
		# land a broad mark. Close up a few km; from orbit larger, to read.
		var km := (0.7 + 1.1 * log(maxf(people, 10.0) / 10.0) / log(10.0)) * (1.0 if close else 4.0)
		var r := km / planet_km
		var up: Vector3 = (points[i] if i < points.size() else (g["direction"] as Vector3)).normalized()
		var basis := Basis.looking_at(up.cross(Vector3.RIGHT if absf(up.y) > 0.9 else Vector3.UP).normalized(), up)
		basis = Basis(basis.x * r, up * r * (0.6 if close else 0.25), basis.z * r)
		var origin: Vector3 = (points[i] if i < points.size() else up) + up * r * 0.25
		mm.set_instance_transform(i, Transform3D(basis, origin))
		mm.set_instance_color(i, settlement_colour(g))


static func settlement_colour(g: Dictionary) -> Color:
	var c := Color(0.98, 0.76, 0.38) if g.get("farming", false) else Color(0.80, 0.74, 0.58)
	var food: float = g.get("food_year", 1.0)
	if float(g.get("hunger", 0.0)) > 0.1:
		c = Color(0.92, 0.22, 0.16)
	elif food < 0.95:
		c = Color(1.0, 0.48, 0.12)
	return c


# --- Rivers (close up) ---------------------------------------------------------------------

func _sync_rivers() -> void:
	if not main.region_view.active:
		_rivers.visible = false
		return
	_rivers.visible = true
	var r: Dictionary = main.sim.get_rivers()
	var from: PackedVector3Array = r.get("from", PackedVector3Array())
	var to: PackedVector3Array = r.get("to", PackedVector3Array())
	var flow: PackedFloat32Array = r.get("flow_km3", PackedFloat32Array())
	var ratio: PackedFloat32Array = r.get("ratio", PackedFloat32Array())
	var known: Array = _known()
	var geo_key := "%d|%.1f|%.3f" % [from.size(), known[1], _exaggeration()]
	if geo_key != _river_geometry_key:
		_river_geometry_key = geo_key
		_build_courses(from, to, flow, known)
		_river_colour_key = ""
	var colour_key := str(hash(ratio))
	if colour_key == _river_colour_key:
		return
	# At speed the rivers change every season: recoloured at most four times a second.
	if _river_colour_key != "" and Time.get_ticks_msec() - _river_ms < 250 and not main.state.get("paused", false):
		return
	_river_ms = Time.get_ticks_msec()
	_river_colour_key = colour_key
	# Each course's ratio by segment, in the course's own order.
	var by_from := {}
	for i in from.size():
		by_from[from[i]] = ratio[i]
	var vertices := PackedVector3Array()
	var colours := PackedColorArray()
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	for course in _courses:
		var pts: PackedVector3Array = course["points"]
		var src: Array = course["sources"]
		var n := pts.size()
		if n < 2:
			continue
		var f: float = course["flow"]
		for k in n:
			var q: float = by_from.get(src[mini(k * src.size() / n, src.size() - 1)], 1.0)
			var width_km := clampf(0.9 + 1.3 * log(maxf(f, 1.5) / 1.5) / log(10.0), 0.9, 5.0)
			width_km *= clampf(0.45 + 0.55 * q, 0.35, 1.8)
			var p := pts[k]
			var up := p.normalized()
			var tangent := pts[mini(k + 1, n - 1)] - pts[maxi(k - 1, 0)]
			var side := up.cross(tangent).normalized() * (width_km * 0.5 / planet_km)
			var col := river_colour(q)
			vertices.append(p - side)
			vertices.append(p + side)
			colours.append(col)
			colours.append(col)
	if vertices.is_empty():
		_rivers.mesh = null
		return
	# Strips per course into triangles.
	var tri_v := PackedVector3Array()
	var tri_c := PackedColorArray()
	var base := 0
	for course in _courses:
		var n: int = (course["points"] as PackedVector3Array).size()
		if n < 2:
			continue
		for k in n - 1:
			var a := base + 2 * k
			for idx in [a, a + 1, a + 2, a + 1, a + 3, a + 2]:
				tri_v.append(vertices[idx])
				tri_c.append(colours[idx])
		base += 2 * n
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = tri_v
	arrays[Mesh.ARRAY_COLOR] = tri_c
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_rivers.mesh = mesh


static func river_colour(q: float) -> Color:
	var normal := Color(0.20, 0.42, 0.62)
	if q < 0.8:
		return normal.lerp(Color(0.62, 0.58, 0.46), clampf((0.8 - q) / 0.6, 0.0, 1.0))
	if q > 1.3:
		return normal.lerp(Color(0.50, 0.44, 0.30), clampf((q - 1.3) / 0.9, 0.0, 1.0))
	return normal


# Chains the segments into courses from each source down, smooths them, and
# places them on the close-up terrain.
func _build_courses(from: PackedVector3Array, to: PackedVector3Array, flow: PackedFloat32Array, known: Array) -> void:
	_courses.clear()
	var next := {}
	var has_donor := {}
	var flow_at := {}
	for i in from.size():
		if flow[i] < DRAWN_KM3:
			continue
		next[from[i]] = to[i]
		has_donor[to[i]] = true
		flow_at[from[i]] = flow[i]
	var lift := RIVER_LIFT_M * _exaggeration() / (float(main.state.get("params", {}).get("radius_km", 6371.0)) * 1000.0)
	var done := {}
	for i in from.size():
		if flow[i] < DRAWN_KM3 or has_donor.has(from[i]):
			continue
		# A course from this source to the sea, or until it joins one already drawn.
		var course: Array = [from[i]]
		var sources: Array = [from[i]]
		var at: Vector3 = from[i]
		var guard := 0
		while next.has(at) and guard < 4000:
			guard += 1
			var nxt: Vector3 = next[at]
			course.append(nxt)
			if done.has(nxt) or not next.has(nxt):
				break
			sources.append(nxt)
			at = nxt
		for p in sources:
			done[p] = true
		# The mouth: the river ends at the coast, halfway to the sea cell.
		var last: Vector3 = course[-1]
		if not next.has(last) and not done.has(last) and course.size() >= 2:
			course[-1] = (course[-2] as Vector3).slerp(last, 0.5)
		var pts := _meander(PackedVector3Array(course), float(flow_at.get(sources[-1], DRAWN_KM3)))
		for pass_i in SMOOTHING:
			pts = _chaikin(pts)
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], pts, _exaggeration(), true)
		for k in placed.size():
			placed[k] = placed[k] + placed[k].normalized() * lift
		_courses.append({"points": placed, "flow": flow_at.get(sources[-1], 1.5), "sources": sources})


# Wanders a course about its cell-to-cell line, the same way every time.
func _meander(pts: PackedVector3Array, flow: float) -> PackedVector3Array:
	if pts.size() < 3:
		return pts
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var amp := MEANDER_KM * clampf(0.6 + 0.4 * log(flow / DRAWN_KM3) / log(10.0), 0.6, 1.6) / planet_km
	var out := PackedVector3Array()
	var along := 0.0
	var phase := fmod(absf(pts[0].x * 97.0 + pts[0].z * 61.0), TAU)
	for k in pts.size():
		var p := pts[k]
		if k > 0:
			along += pts[k - 1].angle_to(p) * planet_km
		if k == 0 or k == pts.size() - 1:
			out.append(p)
			continue
		var tangent := pts[k + 1] - pts[k - 1]
		var side := p.cross(tangent).normalized()
		var w := sin(TAU * along / MEANDER_WAVE_KM + phase) + 0.45 * sin(TAU * along / (MEANDER_WAVE_KM * 0.43) + phase * 1.7)
		out.append((p + side * amp * w).normalized())
		# A point between, so the bends read as bends.
		var mid := p.slerp(pts[k + 1], 0.5)
		var w2 := sin(TAU * (along + 0.5 * p.angle_to(pts[k + 1]) * planet_km) / MEANDER_WAVE_KM + phase + 1.3)
		out.append((mid + side * amp * w2 * 0.8).normalized())
	return out


static func _chaikin(pts: PackedVector3Array) -> PackedVector3Array:
	if pts.size() < 3:
		return pts
	var out := PackedVector3Array([pts[0]])
	for k in pts.size() - 1:
		var a := pts[k]
		var b := pts[k + 1]
		out.append(a.lerp(b, 0.25).normalized())
		out.append(a.lerp(b, 0.75).normalized())
	out.append(pts[pts.size() - 1])
	return out


# --- Rings on the land ------------------------------------------------------------------------

func _sync_marks() -> void:
	var marks: Array = []
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	for p in main.state.get("society", {}).get("problems", []):
		var stage: int = p["stage"]
		if stage != 1 and stage != 2:
			continue
		var col := Color(1.0, 0.68, 0.22, 0.85) if stage == 1 else Color(0.95, 0.25, 0.18, 0.95)
		if int(p.get("quiet", 0)) > 0:
			col.a *= 0.3  # easing: no one at risk now
		marks.append({"direction": p["direction"], "angle": maxf(float(p["radius_km"]), 40.0) / planet_km, "color": col})
		# Where the weather could answer it, when that is elsewhere (a river's upper reaches).
		var target: Vector3 = p.get("target", p["direction"])
		if target.angle_to(p["direction"]) * planet_km > 60.0:
			marks.append({"direction": target, "angle": 25.0 / planet_km, "color": Color(col.r, col.g, col.b, 0.7)})
	# The armed tool's centre, inside its ring.
	if main.weather_tool >= 0 and main.rain_hover != Vector3.ZERO:
		marks.append({"direction": main.rain_hover, "angle": 6.0 / planet_km, "color": Color(1.0, 1.0, 1.0, 0.9)})
	# Where a weather tool's moved moisture would go.
	var pv: Dictionary = main.state.get("preview", {})
	if main.weather_tool >= 0 and pv.get("valid", false) and pv.get("tool", -1) == main.weather_tool:
		var wetter: bool = main.weather_tool == 1
		var col := Color(0.45, 0.70, 1.0, 0.7) if wetter else Color(0.95, 0.62, 0.30, 0.7)
		marks.append({"direction": pv["downwind"], "angle": float(pv["radius_km"]) / planet_km, "color": col})
	main.globe.set_marks(marks)
