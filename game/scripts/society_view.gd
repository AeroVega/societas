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
# Sprint 7:
# - Peoples: each people's land a soft disc of its own colour under each
#   settlement, and its name over its biggest place.
# - Routes between peoples that have met: pale where they only meet, amber
#   with traffic moving along it where they trade, red where they raid.
# - Burned and abandoned places after a raid, fading over decades.
# - Voices: a few of the latest, close up, by the place that spoke.
# - The river tool's preview: the new course in blue, the old bed in sand.
# Sprint 8:
# - A village whose people remember a flood there stands above the flood
#   line, toward its higher side; its old site stays on the riverbank as
#   the footings of houses on a patch of bare ground, joined to the village
#   by a worn path, and labelled close up. Old sites never fade.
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
# Sprint 8 (presentation, logged): a village above the flood line stands this
# share of the way from its district's centre (on the river) toward its higher
# neighbour, about 8 km; its old site stays on the riverbank.
const VILLAGE_SHIFT := 0.3

var main: Node
var _settlements: MultiMeshInstance3D
var _rivers: MeshInstance3D
var _river_geometry_key := ""
var _river_colour_key := ""
var _courses: Array = []         # [{points: PackedVector3Array (on the surface), flow, ratios: PackedFloat32Array}]
var _settle_key := ""
var _settle_ms := 0
var _river_ms := 0
var _voices_ms := 0
# Sprint 7.
const PEOPLE_COLOURS := [Color(0.95, 0.76, 0.31), Color(0.31, 0.77, 0.85), Color(0.84, 0.36, 0.69), Color(0.91, 0.45, 0.23),
	Color(0.61, 0.48, 0.85), Color(0.50, 0.70, 1.0), Color(1.0, 0.56, 0.64), Color(0.85, 0.70, 0.55),
	Color(0.25, 0.75, 0.62), Color(0.80, 0.80, 0.35), Color(0.65, 0.65, 0.70), Color(0.95, 0.55, 0.40)]
const VOICE_SECONDS := 9.0
const VOICES_SHOWN := 3
var _lands: MultiMeshInstance3D
var _marks_mm: MultiMeshInstance3D
var _traffic: MultiMeshInstance3D
var _routes: MeshInstance3D
var _preview_lines: MeshInstance3D
var _overlay: Control              # names and voices, laid out on the screen over their places
var _names: Array = []             # [{label: Label, anchor: Vector3, weight: float}]
var _route_key := ""
var _route_lines: Array = []      # [{points: PackedVector3Array, state: int}]
var _marks_key := ""
var _names_key := ""
var _preview_key := ""
var _voice_seen := -1             # the newest voice already shown
var _voice_key_seen := -1         # the chronicles' change key last read
var _names_ms := 0
var _voice_labels: Array = []     # [{label: Control, anchor: Vector3, until: msec}]
# Sprint 8: old village sites.
const FOOTINGS_PER_SITE := 9
var _footings: MultiMeshInstance3D  # the houses' stone footings
var _site_ground: MultiMeshInstance3D  # the bare ground they stand on
var _site_paths: MeshInstance3D       # the worn path up to the village above
var _sites_key := ""
var _site_labels: Array = []      # [{label: Label, anchor: Vector3}]
# Sprint 9: what the pointer can ask about (filled as each layer is placed),
# and the pins where time stopped for something.
var _settle_groups: Array = []
var _settle_points := PackedVector3Array()
var _mark_list: Array = []
var _mark_points := PackedVector3Array()
var _site_list: Array = []
var _site_points := PackedVector3Array()
var _pins: Array = []              # [{button: Button, anchor: Vector3, direction, title, text, colour, made_ms, ran_ms}]
const PIN_SECONDS := 10.0          # a pin stays this long once time runs again
# Sprint 9 (phase 2): the land each people uses, and routes' traffic.
var _territory: MeshInstance3D     # the land's tint: one colour where one people uses it, striped where two do
var _outline: MeshInstance3D       # each people's outline, with a dark edge beside it so like colours part
var _territory_key := ""
var _traffic_phase := 0.0          # how far the dots have travelled (follows time: still when paused)
var _traffic_ms := 0
const TRAFFIC_DOTS_MAX := 96       # all routes together
const TRAFFIC_DOTS_ROUTE := 8
const PINS_SHOWN := 4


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
	# Sprint 7: peoples' land, marks, routes and their traffic, names, voices, the river preview.
	_lands = _disc_multimesh("PeoplesLand", 0.55)
	_marks_mm = _disc_multimesh("Marks", 0.9)
	_traffic = MultiMeshInstance3D.new()
	_traffic.name = "Traffic"
	var tmm := MultiMesh.new()
	tmm.transform_format = MultiMesh.TRANSFORM_3D
	tmm.use_colors = true
	var dot := SphereMesh.new()
	dot.radius = 1.0
	dot.height = 2.0
	dot.radial_segments = 8
	dot.rings = 4
	dot.material = _unshaded(1.0)
	tmm.mesh = dot
	_traffic.multimesh = tmm
	_traffic.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_traffic.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_traffic)
	_routes = _line_instance("Routes")
	_territory = _line_instance("Territory")
	_outline = _line_instance("Outline")
	_preview_lines = _line_instance("RiverPreview")
	# Sprint 8: old village sites.
	_site_ground = _disc_multimesh("OldSiteGround", 0.8)
	_footings = MultiMeshInstance3D.new()
	_footings.name = "OldSiteFootings"
	var fmm := MultiMesh.new()
	fmm.transform_format = MultiMesh.TRANSFORM_3D
	fmm.use_colors = true
	var block := BoxMesh.new()
	block.size = Vector3(1.0, 1.0, 1.0)
	block.material = _unshaded(1.0)  # the same pale stone whatever the sun (lit, they went black on the shaded side)
	fmm.mesh = block
	_footings.multimesh = fmm
	_footings.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_footings.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_footings)
	_site_paths = _line_instance("OldSitePaths")
	var layer := CanvasLayer.new()
	layer.name = "Labels"
	layer.layer = 0  # over the land, under the interface
	add_child(layer)
	_overlay = Control.new()
	_overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_overlay.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(_overlay)


func clear() -> void:
	_settlements.multimesh.instance_count = 0
	_rivers.mesh = null
	_courses.clear()
	_river_geometry_key = ""
	_river_colour_key = ""
	_settle_key = ""
	_lands.multimesh.instance_count = 0
	_territory.mesh = null
	_outline.mesh = null
	_territory_key = ""
	_marks_mm.multimesh.instance_count = 0
	_footings.multimesh.instance_count = 0
	_site_ground.multimesh.instance_count = 0
	_site_paths.mesh = null
	_sites_key = ""
	_clear_site_labels()
	_traffic.multimesh.instance_count = 0
	_routes.mesh = null
	_preview_lines.mesh = null
	_route_key = ""
	_marks_key = ""
	_names_key = ""
	_preview_key = ""
	_route_lines.clear()
	_clear_names()
	for v in _voice_labels:
		(v["label"] as Node).queue_free()
	_voice_labels.clear()
	_voice_seen = -1
	clear_pins()
	for d in _drift + _war_badges:
		(d["badge"] as Node).queue_free()
	_drift.clear()
	_war_badges.clear()
	_drift_key = ""
	_war_key = ""
	if _war_lines:
		_war_lines.mesh = null
	_settle_groups = []
	_mark_list = []
	_site_list = []
	_voice_key_seen = -1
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
		_overlay.visible = false
		return
	visible = true
	_overlay.visible = true
	_sync_settlements(state)
	_sync_rivers()
	_sync_peoples(state)
	_sync_territory(state)
	_sync_drift(state)
	_sync_war(state)
	_sync_routes(state)
	_sync_land_marks(state)
	_sync_old_sites(state)
	_sync_voices(state)
	_sync_river_preview(state)


func _process(_delta: float) -> void:
	if not visible:
		return
	_sync_marks()
	_move_traffic()
	_fade_voices()
	_age_pins()
	_breathe_war()
	_place_labels()
	_sync_river_preview(main.state)  # follows the armed tool, snapshot or not (cached by its key)


# --- Settlements ----------------------------------------------------------------------

func _sync_settlements(state: Dictionary) -> void:
	var groups: Array = state.get("society", {}).get("groups", [])
	var close: bool = main.region_view.active
	var n_peoples: int = state.get("society", {}).get("peoples", []).size()
	var key := "%s|%.3f|%d|%d|%d" % [str(close), _exaggeration(), groups.size(), n_peoples, zoom_band()]
	# Sizes and colours follow the people at most four times a second while time runs (sprint 7: at
	# 192 places this was the view's biggest cost at speed); a new place, a pause or a new view at once.
	if key == _settle_key and not state.get("paused", false) and Time.get_ticks_msec() - _settle_ms < 250:
		return
	_settle_key = key
	_settle_ms = Time.get_ticks_msec()
	var known: Array = _known()
	var dirs := PackedVector3Array()
	for g in groups:
		dirs.append(village_direction(g))
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	_settle_groups = groups
	_settle_points = points
	var mm := _settlements.multimesh
	mm.instance_count = groups.size()
	var several: bool = state.get("society", {}).get("peoples", []).size() > 1
	var lands := _lands.multimesh
	var halos: bool = several and zoom_band() == 0
	lands.instance_count = groups.size() if halos else 0
	var halo_lift := 40.0 * _exaggeration() / (float(state.get("params", {}).get("radius_km", 6371.0)) * 1000.0)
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
		# Sprint 7: each people's land, a halo of its colour under the settlement
		# (sprint 9: close up only; further out the land's tint says whose it is).
		if halos:
			lands.set_instance_transform(i, _disc_at(points[i] if i < points.size() else up, 13.0 if close else 40.0, halo_lift))
			var c := people_colour(int(g.get("people", 0)))
			lands.set_instance_color(i, Color(c.r, c.g, c.b, 0.45 if close else 0.7))


# Where a village stands: its district's centre, or, above the flood line
# (sprint 8), part of the way toward its higher side.
static func village_direction(g: Dictionary) -> Vector3:
	var at: Vector3 = g["direction"]
	var up: Vector3 = g.get("uphill_direction", Vector3.ZERO)
	if not g.get("above_flood", false) or up == Vector3.ZERO:
		return at
	return at.slerp(up, VILLAGE_SHIFT)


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
	# A moved river changes the courses even when the number of segments stays the same.
	var moves: int = int(main.state.get("society", {}).get("river_moves_made", 0))
	var geo_key := "%d|%d|%.1f|%.3f" % [from.size(), moves, known[1], _exaggeration()]
	if geo_key != _river_geometry_key:
		_river_geometry_key = geo_key
		_build_courses(from, to, flow, known)
		_river_colour_key = ""
	var colour_key := str(hash(ratio))
	if colour_key == _river_colour_key:
		return
	# At speed the rivers change every season: recoloured at most four times a second.
	# At speed the rivers change every season: recoloured a few times a second at a year a second,
	# every second and a half faster (sprint 7: the known land, and its rivers, are larger).
	var speed := int(main.state.get("speed_index", 1))
	var every := 400 if speed <= 1 else (1500 if speed == 2 else 3000)
	if _river_colour_key != "" and Time.get_ticks_msec() - _river_ms < every and not main.state.get("paused", false):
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
	# Sprint 9: a ring that breathes where time stopped for something.
	var pulse := 0.5 + 0.5 * sin(Time.get_ticks_msec() / 1000.0 * TAU * 0.8)
	for pin in _pins:
		var pc: Color = pin["colour"]
		marks.append({"direction": pin["direction"], "angle": (34.0 + 14.0 * pulse) / planet_km, "color": Color(pc.r, pc.g, pc.b, 0.35 + 0.45 * pulse)})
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


# --- Sprint 7: peoples, routes, marks, voices, the river preview ----------------------------

static func people_colour(id: int) -> Color:
	return PEOPLE_COLOURS[posmod(id, PEOPLE_COLOURS.size())]


func _unshaded(alpha: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	if alpha < 1.0:
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat.albedo_color = Color(1, 1, 1, alpha)
		mat.no_depth_test = false
	return mat


func _disc_multimesh(node_name: String, alpha: float) -> MultiMeshInstance3D:
	var inst := MultiMeshInstance3D.new()
	inst.name = node_name
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var disc := CylinderMesh.new()
	disc.top_radius = 1.0
	disc.bottom_radius = 1.0
	disc.height = 0.05
	disc.radial_segments = 20
	disc.rings = 1
	disc.material = _unshaded(alpha)
	mm.mesh = disc
	inst.multimesh = mm
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


func _line_instance(node_name: String) -> MeshInstance3D:
	var inst := MeshInstance3D.new()
	inst.name = node_name
	var mat := _unshaded(1.0)
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	inst.material_override = mat
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


func _planet_km() -> float:
	return float(main.state.get("params", {}).get("radius_km", 6371.0))


# A flat disc lying on the ground at a point, `km` across.
func _disc_at(point: Vector3, km: float, lift: float) -> Transform3D:
	var up := point.normalized()
	var r := km / _planet_km()
	var basis := Basis.looking_at(up.cross(Vector3.RIGHT if absf(up.y) > 0.9 else Vector3.UP).normalized(), up)
	basis = Basis(basis.x * r, up * r, basis.z * r)  # a thin disc: its height scales with it
	return Transform3D(basis, point + up * lift)


# Each people's land (a disc of its colour under each settlement) and its name.
func _sync_peoples(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var peoples: Array = so.get("peoples", [])
	var close: bool = main.region_view.active
	# Only once there is more than one people does each people's colour (and name) mean something.
	if peoples.size() <= 1:
		if not _names.is_empty():
			_clear_names()
		_names_key = ""
		return
	# The labels change only when the peoples do; their places follow a few times a second.
	var key := "%s|" % str(close)
	for p in peoples:
		key += "%d:%s:%d|" % [p["id"], p["name"], 1 if int(p.get("groups", 0)) > 0 else 0]
	var rebuilt := key != _names_key
	if rebuilt:
		_names_key = key
		_clear_names()
		var home := Label.new()
		home.text = "the homeland"
		home.add_theme_font_size_override("font_size", 15)
		home.add_theme_color_override("font_color", Color(0.92, 0.92, 0.88, 0.85))
		home.add_theme_color_override("font_outline_color", Color(0.04, 0.04, 0.06, 0.8))
		home.add_theme_constant_override("outline_size", 6)
		home.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_overlay.add_child(home)
		_names.append({"label": home, "id": -1, "anchor": Vector3.UP, "weight": -1.0})
		for p in peoples:
			if int(p.get("groups", 0)) <= 0:
				continue
			var label := Label.new()
			label.text = String(p["name"]).trim_prefix("the ")
			label.add_theme_font_size_override("font_size", 26 if close else 20)
			label.add_theme_color_override("font_color", people_colour(int(p["id"])).lightened(0.3))
			label.add_theme_color_override("font_outline_color", Color(0.04, 0.04, 0.06, 0.9))
			label.add_theme_constant_override("outline_size", 8)
			label.mouse_filter = Control.MOUSE_FILTER_IGNORE
			_overlay.add_child(label)
			_names.append({"label": label, "id": int(p["id"]), "anchor": Vector3.UP, "weight": float(p["population"])})
	elif Time.get_ticks_msec() - _names_ms < 300:
		return
	_names_ms = Time.get_ticks_msec()
	# Where each name sits: over its people's biggest place, the homeland over the species' origin.
	var by_id := {}
	for p in peoples:
		by_id[int(p["id"])] = p
	var dirs := PackedVector3Array()
	for n in _names:
		var id: int = n["id"]
		dirs.append(state.get("species", {}).get("direction", Vector3.UP) if id < 0 else by_id.get(id, {}).get("heart", Vector3.UP))
		if id >= 0 and by_id.has(id):
			n["weight"] = float(by_id[id]["population"])
	var known: Array = _known()
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	for i in _names.size():
		_names[i]["anchor"] = placed[i] if i < placed.size() else dirs[i]
	_names.sort_custom(func(a, b): return a["weight"] > b["weight"])


func _clear_names() -> void:
	for n in _names:
		(n["label"] as Node).queue_free()
	_names.clear()


# Routes between peoples that have met, and the traffic along trading ones.
func _sync_routes(state: Dictionary) -> void:
	var contacts: Array = state.get("society", {}).get("contacts", [])
	var moves: Array = state.get("society", {}).get("river_moves", [])
	var now_years: float = state.get("time_years", 0.0)
	var close: bool = main.region_view.active
	var fading := 0
	for m in moves:
		if now_years - float(m["years"]) <= 50.0:
			fading = int(now_years / 5.0)
	var key := "%s|%.3f|%d|%d|" % [str(close), _exaggeration(), moves.size(), fading]
	for c in contacts:
		key += "%d-%d:%d:%d:%d:%d:%d|" % [c["a"], c["b"], c["state"], (c["path"] as PackedVector3Array).size(), int(c.get("current", true)),
			traffic_step(c), int(c.get("war", false))]
	if key == _route_key:
		return
	_route_key = key
	_route_lines.clear()
	var known: Array = _known()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var lift := 90.0 * _exaggeration() / (_planet_km() * 1000.0)
	for c in contacts:
		if not c.get("current", true):
			continue
		var path: PackedVector3Array = c["path"]
		if path.size() < 2:
			continue
		var pts := path
		for pass_i in 2:
			pts = _chaikin(pts)
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], pts, _exaggeration(), close)
		for k in placed.size():
			placed[k] = placed[k] + placed[k].normalized() * lift
		var state_i: int = c["state"]
		_route_lines.append({"points": placed, "state": state_i, "contact": c})
		var col := Color(0.92, 0.86, 0.70, 0.55)
		if state_i == 1:
			col = Color(1.0, 0.78, 0.30, 0.9)
		elif state_i == 2:
			col = Color(0.95, 0.28, 0.20, 0.9)
		# The route's breadth says how busy it is, with or without motion.
		var width_km := (1.6 if close else 4.5) * (1.0 if state_i == 0 else 1.5) * (1.0 + 0.35 * traffic_step(c) if state_i == 1 else 1.0)
		_ribbon(placed, width_km, col, verts, cols, state_i == 0)
	# A moved river's dry old bed, for half a century, fading.
	for m in moves:
		var age := now_years - float(m["years"])
		var bed: PackedVector3Array = m.get("dried", PackedVector3Array())
		if age > 50.0 or bed.size() < 2:
			continue
		var placed_bed: PackedVector3Array = main.sim.surface_points(known[0], known[1], _chaikin(bed), _exaggeration(), close)
		for k in placed_bed.size():
			placed_bed[k] = placed_bed[k] + placed_bed[k].normalized() * lift * 1.4
		_ribbon(placed_bed, 2.6 if close else 6.0, Color(0.86, 0.74, 0.52, 0.9 * (1.0 - age / 60.0)), verts, cols, true)
	if verts.is_empty():
		_routes.mesh = null
		_traffic.multimesh.instance_count = 0
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_routes.mesh = mesh


# A ribbon along points, as triangles; dashed leaves every other stretch out.
func _ribbon(pts: PackedVector3Array, width_km: float, col: Color, verts: PackedVector3Array, cols: PackedColorArray, dashed: bool) -> void:
	var half := width_km * 0.5 / _planet_km()
	for k in pts.size() - 1:
		if dashed and k % 2 == 1:
			continue
		var a := pts[k]
		var b := pts[k + 1]
		var side := a.normalized().cross(b - a).normalized() * half
		for v in [a - side, a + side, b - side, a + side, b + side, b - side]:
			verts.append(v)
			cols.append(col)


# Sprint 9: traffic. Dots move along a trading route from the side that
# gives to the side that takes; how many follows the food the route carried
# in its last full year (and salt, a steady trickle). They are traffic, not
# people or loads: none on a route that carries nothing, more on a busy one.
# They move only while time runs, a little faster at the faster speeds; with
# reduced motion they stand evenly along the route. Close up and regional
# only; from orbit the route's breadth says it.
static func traffic_step(c: Dictionary) -> int:
	if int(c.get("state", 0)) != 1 or not c.get("current", true) or c.get("war", false):
		return 0
	var food: float = float(c.get("traffic", 0.0))
	var salt := 1 if c.get("salt_ab", false) or c.get("salt_ba", false) else 0
	return mini(TRAFFIC_DOTS_ROUTE, salt + clampi(int(round(2.0 * log(1.0 + food) / log(10.0))), 0, TRAFFIC_DOTS_ROUTE - 1))


func _move_traffic() -> void:
	var now := Time.get_ticks_msec()
	var dt := minf(float(now - _traffic_ms) / 1000.0, 0.1) if _traffic_ms > 0 else 0.0
	_traffic_ms = now
	var mm := _traffic.multimesh
	if zoom_band() == 2:
		mm.instance_count = 0
		return
	var running: bool = not main.state.get("paused", true)
	if running and not UiMotion.reduced():
		_traffic_phase += dt * 0.05 * (1.0 + 0.25 * float(main.state.get("speed_index", 1)))
	var plan: Array = []  # [points, count, a_to_b share]
	var total := 0
	for r in _route_lines:
		var c: Dictionary = r.get("contact", {})
		var n := traffic_step(c)
		if n <= 0 or (r["points"] as PackedVector3Array).size() < 2:
			continue
		var fab := float(c.get("food_ab", 0.0)) + (1.0 if c.get("salt_ab", false) else 0.0)
		var fba := float(c.get("food_ba", 0.0)) + (1.0 if c.get("salt_ba", false) else 0.0)
		plan.append([r["points"], n, fab / maxf(fab + fba, 1e-9) if fab + fba > 0.0 else 0.5])
		total += n
	var scale := minf(1.0, float(TRAFFIC_DOTS_MAX) / maxf(float(total), 1.0))
	var count := 0
	for pl in plan:
		pl[1] = maxi(1, int(round(pl[1] * scale)))
		count += pl[1]
	mm.instance_count = count
	if count == 0:
		return
	var close: bool = zoom_band() == 0
	var r_km := 0.6 if close else 1.5
	var s := r_km / _planet_km()
	var i := 0
	for pl in plan:
		var pts: PackedVector3Array = pl[0]
		var n: int = pl[1]
		var forward := int(round(n * float(pl[2])))
		for j in n:
			var f := fposmod((0.0 if UiMotion.reduced() else _traffic_phase) + (float(j) + 0.5) / n, 1.0)
			var u := f if j < forward else 1.0 - f   # giver to taker
			var x := u * (pts.size() - 1)
			var k := mini(int(x), pts.size() - 2)
			var p := pts[k].lerp(pts[k + 1], x - k)
			mm.set_instance_transform(i, Transform3D(Basis().scaled(Vector3(s, s, s)), p + p.normalized() * s))
			mm.set_instance_color(i, Color(1.0, 0.93, 0.70))
			i += 1


# 0 close up, 1 regional (the close-up camera pulled back), 2 the planet view.
func zoom_band() -> int:
	if not main.region_view.active:
		return 2
	return 0 if main.region_view.dist <= 0.05 else 1


# Sprint 9: the land each people uses (the core's land use: villages and the
# land they work, never empty land). One people's land is tinted its colour;
# land two peoples share is striped in both; the outline runs inside each
# people's edge in its colour over a dark line, so two peoples whose colours
# are alike still part where their lands meet. No land is drawn from orbit
# close to the halo's size: there the tint alone.
func _sync_territory(state: Dictionary) -> void:
	var lu: Dictionary = state.get("society", {}).get("land_use", {})
	var several: bool = state.get("society", {}).get("peoples", []).size() > 1
	var band := zoom_band()
	var key := "%s|%d|%.3f|%s" % [str(lu.get("key", 0)), band, _exaggeration(), str(several)]
	if key == _territory_key:
		return
	_territory_key = key
	var cells: PackedInt32Array = lu.get("cells", PackedInt32Array())
	if not several or cells.is_empty():
		_territory.mesh = null
		_outline.mesh = null
		return
	var people: PackedInt32Array = lu["people"]
	var other: PackedInt32Array = lu["other"]
	var centers: PackedVector3Array = lu["centers"]
	var corners: PackedVector3Array = lu["corners"]
	var counts: PackedInt32Array = lu["corner_counts"]
	var known: Array = _known()
	var close: bool = main.region_view.active
	var lift := (30.0 if close else 60.0) * _exaggeration() / (_planet_km() * 1000.0)
	# Every point drapes on the land in one call: centres, then corners.
	var dirs := PackedVector3Array(centers)
	dirs.append_array(corners)
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var alpha := 0.16 if band == 0 else (0.30 if band == 1 else 0.42)
	var at := centers.size()
	for i in cells.size():
		var n: int = counts[i]
		var c: Vector3 = placed[i] + placed[i].normalized() * lift
		var c1 := people_colour(people[i])
		var c2 := people_colour(other[i]) if other[i] >= 0 else c1
		for k in n:
			var a: Vector3 = placed[at + k]
			var b: Vector3 = placed[at + (k + 1) % n]
			a += a.normalized() * lift
			b += b.normalized() * lift
			var col := c1 if (other[i] < 0 or k % 2 == 0) else c2
			verts.append_array([c, a, b])
			for v in 3:
				cols.append(Color(col.r, col.g, col.b, alpha))
		at += n
	_territory.mesh = _mesh_of(verts, cols)
	# The outline.
	var ea: PackedVector3Array = lu["edge_a"]
	var eb: PackedVector3Array = lu["edge_b"]
	var ein: PackedVector3Array = lu["edge_inside"]
	var ep: PackedInt32Array = lu["edge_people"]
	var inset := 0.14  # of the way toward the cell's centre: a neighbour's line runs beside, not on top
	var edirs := PackedVector3Array()
	for i in ea.size():
		edirs.append(ea[i].slerp(ein[i], inset))
		edirs.append(eb[i].slerp(ein[i], inset))
	var eplaced: PackedVector3Array = main.sim.surface_points(known[0], known[1], edirs, _exaggeration(), close)
	var lverts := PackedVector3Array()
	var lcols := PackedColorArray()
	var w_km := 0.6 if band == 0 else (2.2 if band == 1 else 6.0)
	for pass_i in 2:
		for i in ea.size():
			var a: Vector3 = eplaced[2 * i]
			var b: Vector3 = eplaced[2 * i + 1]
			a += a.normalized() * lift * 1.5
			b += b.normalized() * lift * 1.5
			if pass_i == 0:
				_ribbon(PackedVector3Array([a, b]), w_km * 2.2, Color(0.04, 0.04, 0.06, 0.65), lverts, lcols, false)
			else:
				var pc := people_colour(ep[i]).lightened(0.2)
				_ribbon(PackedVector3Array([a, b]), w_km, Color(pc.r, pc.g, pc.b, 0.95), lverts, lcols, false)
	_outline.mesh = _mesh_of(lverts, lcols)


func _mesh_of(verts: PackedVector3Array, cols: PackedColorArray) -> ArrayMesh:
	if verts.is_empty():
		return null
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# Burned and abandoned places, fading over the decades they show.
func _sync_land_marks(state: Dictionary) -> void:
	var marks: Array = []
	for m in state.get("society", {}).get("marks", []):
		if int(m["kind"]) != 2:  # old village sites are drawn on their own (sprint 8)
			marks.append(m)
	if marks.is_empty():
		if _marks_mm.multimesh.instance_count != 0:
			_marks_mm.multimesh.instance_count = 0
		_marks_key = ""
		_mark_list = []
		return
	var close: bool = main.region_view.active
	var now: float = state.get("time_years", 0.0)
	var key := "%d|%s|%.3f|%d" % [marks.size(), str(close), _exaggeration(), int(now / 5.0)]
	if key == _marks_key:
		return
	_marks_key = key
	var mm := _marks_mm.multimesh
	mm.instance_count = marks.size()
	if marks.is_empty():
		return
	var known: Array = _known()
	var dirs := PackedVector3Array()
	for m in marks:
		dirs.append(m["direction"])
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	_mark_list = marks
	_mark_points = points
	var lift := 70.0 * _exaggeration() / (_planet_km() * 1000.0)
	for i in marks.size():
		var m: Dictionary = marks[i]
		var age := clampf((now - float(m["years"])) / 40.0, 0.0, 1.0)
		var burned: bool = int(m["kind"]) == 0
		var c := Color(0.16, 0.08, 0.06) if burned else Color(0.55, 0.55, 0.55)
		c.a = 0.95 * (1.0 - age) + 0.15
		mm.set_instance_transform(i, _disc_at(points[i] if i < points.size() else dirs[i], (16.0 if close else 30.0) * (1.0 if burned else 0.8), lift))
		mm.set_instance_color(i, c)


# Sprint 8: old village sites. Each is a patch of bare ground on the
# riverbank with the stone footings of a ring of houses, and a worn path up
# to the village that stands above the flood line now. Labelled close up.
# They don't fade: the land keeps them.
func _sync_old_sites(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var sites: Array = []
	for m in so.get("marks", []):
		if int(m["kind"]) == 2:
			sites.append(m)
	var close: bool = main.region_view.active
	var key := "%d|%s|%.3f" % [sites.size(), str(close), _exaggeration()]
	if not sites.is_empty():
		# The paths follow their villages (a raid can move one).
		for g in so.get("groups", []):
			if g.get("above_flood", false):
				key += "|%d:%d" % [int(g["id"]), hash(g["direction"])]
	if key == _sites_key:
		return
	_sites_key = key
	_clear_site_labels()
	var fmm := _footings.multimesh
	var gmm := _site_ground.multimesh
	if sites.is_empty():
		_site_list = []
		fmm.instance_count = 0
		gmm.instance_count = 0
		_site_paths.mesh = null
		return
	# Where each village stands now (above the flood line), by group id.
	var villages := {}
	for g in so.get("groups", []):
		villages[int(g["id"])] = village_direction(g)
	var known: Array = _known()
	var dirs := PackedVector3Array()
	for m in sites:
		dirs.append(m["direction"])
	var points: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
	_site_list = sites
	_site_points = points
	var planet := _planet_km()
	var lift := 60.0 * _exaggeration() / (planet * 1000.0)
	# Close up, footings a few hundred metres across in a ring a few km wide;
	# from orbit the bare ground alone, larger, to be found at all.
	fmm.instance_count = sites.size() * FOOTINGS_PER_SITE if close else 0
	gmm.instance_count = sites.size()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var emerged: float = state.get("species", {}).get("emerged_years", 0.0)
	for i in sites.size():
		var m: Dictionary = sites[i]
		var at: Vector3 = points[i] if i < points.size() else (m["direction"] as Vector3)
		var up := at.normalized()
		# Grey-green, grown over: not the dark of a burned village or the grey of one abandoned in a raid.
		gmm.set_instance_transform(i, _disc_at(at, 10.0 if close else 22.0, lift * 0.5))
		gmm.set_instance_color(i, Color(0.46, 0.52, 0.42, 0.8))
		if close:
			var east := up.cross(Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT).normalized()
			var north := up.cross(east).normalized()
			var site_key := int(m.get("cell", i))
			for k in FOOTINGS_PER_SITE:
				# A ring of house footings, the same every time for a site (by its cell).
				var a := TAU * float(k) / FOOTINGS_PER_SITE + 0.37 * float(site_key % 7)
				var ring_km := 2.6 + 0.8 * sin(float(site_key + 3 * k))
				var p := (at + (east * cos(a) + north * sin(a)) * (ring_km / planet)).normalized() * at.length()
				var w := (1.0 + 0.3 * cos(float(site_key * 5 + k))) / planet
				var basis := Basis.looking_at(east.rotated(up, a), up)
				basis = Basis(basis.x * w, up * (0.35 / planet), basis.z * w * 1.5)
				fmm.set_instance_transform(i * FOOTINGS_PER_SITE + k, Transform3D(basis, p + up * lift))
				fmm.set_instance_color(i * FOOTINGS_PER_SITE + k, Color(0.90, 0.86, 0.76))
		# The worn path up to the village above.
		var group_id := int(m.get("group", -1))
		if villages.has(group_id):
			var to: Vector3 = villages[group_id]
			var path := PackedVector3Array()
			for s in 9:
				path.append((m["direction"] as Vector3).slerp(to, float(s) / 8.0))
			var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], path, _exaggeration(), close)
			for k in placed.size():
				placed[k] = placed[k] + placed[k].normalized() * lift
			_ribbon(placed, 1.4 if close else 3.0, Color(0.93, 0.87, 0.70, 0.95), verts, cols, false)
		# Its label, close up.
		if close:
			var label := Label.new()
			label.text = "old village · left in year %d" % (int(floor(float(m["years"]) - emerged)) + 1)
			label.add_theme_font_size_override("font_size", 16)
			label.add_theme_color_override("font_color", Color(0.93, 0.87, 0.74))
			label.add_theme_color_override("font_outline_color", Color(0.04, 0.04, 0.06, 0.9))
			label.add_theme_constant_override("outline_size", 6)
			label.mouse_filter = Control.MOUSE_FILTER_IGNORE
			_overlay.add_child(label)
			_site_labels.append({"label": label, "anchor": at + up * lift})
	if verts.is_empty():
		_site_paths.mesh = null
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_site_paths.mesh = mesh


func _clear_site_labels() -> void:
	for s in _site_labels:
		(s["label"] as Node).queue_free()
	_site_labels.clear()


# The old village site at a cell, if any (for the inspector).
static func old_site_at(state: Dictionary, cell: int) -> Dictionary:
	for m in state.get("society", {}).get("marks", []):
		if int(m["kind"]) == 2 and int(m.get("cell", -1)) == cell:
			return m
	return {}


# The latest voices, close up, by the place that spoke: a few at a time,
# each for some seconds.
func _sync_voices(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	# Voices on the land close up, and only at speeds where one can be read before the next
	# (up to 3 years a second); the chronicles panel keeps them all.
	var readable: bool = int(state.get("speed_index", 1)) <= 2 or bool(state.get("paused", false))
	if not main.region_view.active or not readable:
		for v in _voice_labels:
			(v["label"] as Node).queue_free()
		_voice_labels.clear()
		return
	if int(so.get("voice_count", 0)) == 0:
		return
	var vk: int = int(so.get("voice_key", 0))
	if vk == _voice_key_seen or (Time.get_ticks_msec() - _voices_ms < 1000 and not state.get("paused", false)):
		return
	_voice_key_seen = vk
	_voices_ms = Time.get_ticks_msec()
	var voices: Array = main.sim.get_voices()
	if voices.is_empty():
		return
	var newest: int = voices[-1]["id"]
	if _voice_seen < 0:
		_voice_seen = newest - 2  # on entering, the last couple
	if newest <= _voice_seen:
		return
	var known: Array = _known()
	for v in voices:
		if int(v["id"]) <= _voice_seen:
			continue
		var dir: Vector3 = v["direction"]
		if dir.angle_to(known[0]) * _planet_km() > float(known[1]):
			continue
		_show_voice(v, known)
	_voice_seen = newest


# Sprint 9: a voice is a small speech mark of its people's colour over the
# place that spoke; the words show when the pointer rests on it, and the
# chronicles keep them all.
func _show_voice(v: Dictionary, known: Array) -> void:
	while _voice_labels.size() >= VOICES_SHOWN:
		(_voice_labels[0]["label"] as Node).queue_free()
		_voice_labels.remove_at(0)
	var mark := UiIcons.view("voices", 26, Color(0.06, 0.06, 0.08))
	mark.fill = people_colour(int(v["people"]))
	_overlay.add_child(mark)
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([v["direction"]]), _exaggeration(), true)
	var at: Vector3 = placed[0] if placed.size() > 0 else (v["direction"] as Vector3)
	_voice_labels.append({"label": mark, "anchor": at, "until": Time.get_ticks_msec() + int(VOICE_SECONDS * 1000.0),
		"text": String(v["text"]), "by": "%s, %s of %s" % [v["speaker"], v["role"], v["people_name"]], "people": int(v["people"])})


func _fade_voices() -> void:
	var now := Time.get_ticks_msec()
	for i in range(_voice_labels.size() - 1, -1, -1):
		var v: Dictionary = _voice_labels[i]
		var left := int(v["until"]) - now
		var panel: Control = v["label"]
		if left <= 0:
			panel.queue_free()
			_voice_labels.remove_at(i)
		elif left < 1500:
			panel.modulate.a = left / 1500.0


# Lays the names and voices out on the screen over their places: hidden on
# the far side of the globe, and never on top of one another (the bigger
# people's name, and the newer voice, win).
func _place_labels() -> void:
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return
	var taken: Array[Rect2] = []
	var screen := get_viewport().get_visible_rect()
	# Pins where time stopped come first: they are why the view is here.
	for pin in _pins:
		var b: Control = pin["button"]
		var pp := _screen_point(cam, pin["anchor"])
		if pp.x < -1e8:
			b.visible = false
			continue
		b.visible = true
		var bs := b.get_combined_minimum_size()
		var brect := Rect2(pp - Vector2(bs.x * 0.5, bs.y + 18.0), bs)
		b.position = brect.position
		b.size = bs
		taken.append(brect)
	# Wars and peoples drifting apart, by their places.
	for d in _war_badges + _drift:
		var db: Control = d["badge"]
		var dp := _screen_point(cam, d["anchor"])
		if dp.x < -1e8:
			db.visible = false
			continue
		db.visible = true
		var ds := db.get_combined_minimum_size()
		var drect := Rect2(dp - Vector2(ds.x * 0.5, ds.y + 30.0), ds)
		db.position = drect.position
		db.size = ds
		taken.append(drect)
	# Names next: a people's name matters more than any one voice.
	for n in _names:
		var label: Label = n["label"]
		var p := _screen_point(cam, n["anchor"])
		if p.x < -1e8:
			label.visible = false
			continue
		var size := label.get_combined_minimum_size()
		var rect := Rect2(p - size * 0.5, size)
		var clash := false
		for r in taken:
			clash = clash or rect.intersects(r.grow(4.0))
		label.visible = not clash
		if clash:
			continue
		label.position = rect.position
		taken.append(rect)
	# Sprint 8: old village sites' labels, close up, after the names.
	for s in _site_labels:
		var site_label: Label = s["label"]
		var sp := _screen_point(cam, s["anchor"])
		if sp.x < -1e8 or not main.region_view.active:
			site_label.visible = false
			continue
		var ssize := site_label.get_combined_minimum_size()
		var srect := Rect2(sp + Vector2(-ssize.x * 0.5, 10.0), ssize)
		var sclash := false
		for r in taken:
			sclash = sclash or srect.intersects(r.grow(4.0))
		site_label.visible = not sclash
		if sclash:
			continue
		site_label.position = srect.position
		taken.append(srect)
	# Voices only close up; they keep clear of the names, each other and the panels at the sides.
	if not main.region_view.active:
		for v in _voice_labels:
			(v["label"] as Node).queue_free()
		_voice_labels.clear()
		return
	for i in range(_voice_labels.size() - 1, -1, -1):
		var v: Dictionary = _voice_labels[i]
		var panel: Control = v["label"]
		var p := _screen_point(cam, v["anchor"])
		if p.x < -1e8:
			panel.visible = false
			continue
		panel.visible = true
		var size := panel.get_combined_minimum_size()
		var rect := Rect2(p - Vector2(size.x * 0.5, size.y + 14.0), size)
		rect.position.x = clampf(rect.position.x, 8.0, screen.size.x - 8.0 - size.x)
		rect.position.y = clampf(rect.position.y, 90.0, screen.size.y - 90.0 - size.y)
		for pass_i in 4:
			for r in taken:
				if rect.intersects(r.grow(4.0)):
					rect.position.y = r.position.y - size.y - 8.0
		# No room left without covering another card or name: the older voice gives way.
		var blocked := rect.position.y < 90.0
		for r in taken:
			blocked = blocked or rect.intersects(r.grow(2.0))
		panel.visible = not blocked
		if blocked:
			continue
		panel.position = rect.position
		taken.append(rect)


# A point on the planet on the screen, or far off when it is behind the globe or the camera.
func _screen_point(cam: Camera3D, at: Vector3) -> Vector2:
	if cam.is_position_behind(at):
		return Vector2(-1e9, -1e9)
	var to_cam := cam.global_position - at
	if at.normalized().dot(to_cam.normalized()) < -0.05:
		return Vector2(-1e9, -1e9)
	return cam.unproject_position(at)


# The river tool's preview: where the river would run, and the bed that would dry.
func _sync_river_preview(state: Dictionary) -> void:
	var rp: Dictionary = state.get("river_preview", {})
	if not rp.get("armed", false) or not rp.get("valid", false) or main.weather_tool != 2:
		_preview_lines.mesh = null
		_preview_key = ""
		return
	var new_course: PackedVector3Array = rp.get("new_course", PackedVector3Array())
	var old_course: PackedVector3Array = rp.get("old_course", PackedVector3Array())
	var close: bool = main.region_view.active
	var key := "%s|%s|%s|%.3f" % [str(hash(new_course)), str(hash(old_course)), str(close), _exaggeration()]
	if key == _preview_key:
		return
	_preview_key = key
	var known: Array = _known()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var lift := 140.0 * _exaggeration() / (_planet_km() * 1000.0)
	for pair in [[old_course, Color(1.0, 0.62, 0.25, 0.95), true], [new_course, Color(0.45, 1.0, 1.0, 1.0), false]]:
		var pts: PackedVector3Array = pair[0]
		if pts.size() < 2:
			continue
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], _chaikin(pts), _exaggeration(), close)
		for k in placed.size():
			placed[k] = placed[k] + placed[k].normalized() * lift
		_ribbon(placed, 5.0 if close else 9.0, pair[1], verts, cols, pair[2])
	if verts.is_empty():
		_preview_lines.mesh = null
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_preview_lines.mesh = mesh


# --- Sprint 9: pins where time stopped, and what the pointer is over --------------------------

const HUNGER_MARK := Color(0.95, 0.36, 0.28)


# A pin on the land where something stopped time: an icon and a word or two;
# the pointer on it says what happened, a click opens the record.
func add_pin(direction: Vector3, icon: String, title: String, text: String, colour: Color) -> void:
	while _pins.size() >= PINS_SHOWN:
		(_pins[0]["button"] as Node).queue_free()
		_pins.remove_at(0)
	var b := Button.new()
	b.focus_mode = Control.FOCUS_NONE
	b.mouse_filter = Control.MOUSE_FILTER_STOP
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.06, 0.06, 0.08, 0.88)
	style.border_color = Color(colour, 0.9)
	style.set_border_width_all(2)
	style.set_corner_radius_all(14)
	for st in ["normal", "hover", "pressed", "focus"]:
		var sb: StyleBoxFlat = style.duplicate()
		if st == "hover":
			sb.bg_color = Color(0.12, 0.12, 0.15, 0.95)
		b.add_theme_stylebox_override(st, sb)
	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 6)
	var ic := UiIcons.view(icon, 18, colour)
	ic.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(ic)
	var l := Label.new()
	l.text = title
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(l)
	b.add_child(row)
	row.position = Vector2(8, 3)
	var fit := func(): b.custom_minimum_size = row.get_combined_minimum_size() + Vector2(18, 6)
	row.minimum_size_changed.connect(fit)
	fit.call()
	b.pressed.connect(func(): main.toggle_history())
	_overlay.add_child(b)
	var known: Array = _known()
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([direction]), _exaggeration(), main.region_view.active)
	_pins.append({"button": b, "anchor": placed[0] if placed.size() > 0 else direction, "direction": direction,
		"title": title, "text": text, "colour": colour, "icon": icon, "made_ms": Time.get_ticks_msec(), "ran_ms": -1})


func clear_pins() -> void:
	for p in _pins:
		(p["button"] as Node).queue_free()
	_pins.clear()


# A pin stays while time is stopped, then fades once time has run a while.
func _age_pins() -> void:
	var running: bool = not main.state.get("paused", true)
	var now := Time.get_ticks_msec()
	for i in range(_pins.size() - 1, -1, -1):
		var p: Dictionary = _pins[i]
		if running and int(p["ran_ms"]) < 0:
			p["ran_ms"] = now
		if int(p["ran_ms"]) < 0:
			continue
		var left := PIN_SECONDS * 1000.0 - float(now - int(p["ran_ms"]))
		var b: Control = p["button"]
		if left <= 0.0:
			b.queue_free()
			_pins.remove_at(i)
		elif left < 1500.0:
			b.modulate.a = left / 1500.0


# What is under a point of the screen, in a few words (the HUD shows it by
# the pointer). Empty when nothing of the people's world is there.
func hover_info(screen: Vector2) -> Dictionary:
	if not visible:
		return {}
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return {}
	var so: Dictionary = main.state.get("society", {})
	var emerged: float = main.state.get("species", {}).get("emerged_years", 0.0)
	var names := {}
	for q in so.get("peoples", []):
		names[int(q["id"])] = String(q["name"])  # "the Vaikaitan": inside a line
	for pin in _pins:
		var b: Control = pin["button"]
		if b.visible and Rect2(b.position, b.size).has_point(screen):
			return {"icon": pin["icon"], "colour": pin["colour"], "title": pin["title"], "lines": [pin["text"], "Click: the record"]}
	for d in _war_badges + _drift:
		var db: Control = d["badge"]
		if db.visible and Rect2(db.position, db.size).grow(4.0).has_point(screen):
			return d["info"]
	for v in _voice_labels:
		var mark: Control = v["label"]
		if mark.visible and Rect2(mark.position, mark.size).grow(4.0).has_point(screen):
			return {"people": v["people"], "icon": "voices", "title": "“%s”" % v["text"], "lines": ["— " + String(v["by"])]}
	var close: bool = main.region_view.active
	# The nearest settlement within reach of the pointer.
	var best := -1
	var best_d := 18.0 if close else 12.0
	for i in mini(_settle_groups.size(), _settle_points.size()):
		var p := _screen_point(cam, _settle_points[i])
		if p.x < -1e8:
			continue
		var d := p.distance_to(screen)
		if d < best_d:
			best_d = d
			best = i
	if best >= 0:
		var g: Dictionary = _settle_groups[best]
		var way: int = int(g.get("way", 0))
		var kind := "Village" if way == 1 else ("Herders' camp" if way == 2 else "Band of foragers")
		var lines: Array = ["%s of %s · %s people" % [kind, names.get(int(g["people"]), "?"), Part2Hud.num(g["population"])]]
		if float(g.get("hunger", 0.0)) > 0.1:
			lines.append("Hungry now")
		else:
			lines.append("Food for %s ahead" % Part2Hud.months(float(g.get("food_year", 1.0))))
		if g.get("above_flood", false):
			lines.append("Built above the flood line since year %d" % (int(floor(float(g.get("above_flood_years", 0.0)) - emerged)) + 1))
		return {"people": int(g["people"]), "icon": ["forage", "farm", "herd"][clampi(way, 0, 2)],
			"title": EonFilm._sentence(String(g.get("place", ""))), "lines": lines}
	for i in mini(_site_list.size(), _site_points.size()):
		var p := _screen_point(cam, _site_points[i])
		if p.x > -1e8 and p.distance_to(screen) < (22.0 if close else 12.0):
			var m: Dictionary = _site_list[i]
			return {"icon": "village", "colour": Color(0.80, 0.86, 0.72), "title": "Old village site",
				"lines": ["Left in year %d" % (int(floor(float(m["years"]) - emerged)) + 1), "Click to read it"]}
	for i in mini(_mark_list.size(), _mark_points.size()):
		var p := _screen_point(cam, _mark_points[i])
		if p.x > -1e8 and p.distance_to(screen) < (18.0 if close else 10.0):
			var m: Dictionary = _mark_list[i]
			var burned: bool = int(m["kind"]) == 0
			return {"icon": "raid" if burned else "village", "colour": HUNGER_MARK if burned else UiTheme.MUTED,
				"title": "Burned village" if burned else "Abandoned village",
				"lines": ["%s · year %d" % [names.get(int(m.get("people", -1)), ""), int(floor(float(m["years"]) - emerged)) + 1]]}
	# A route under the pointer.
	for r in _route_lines:
		var pts: PackedVector3Array = r["points"]
		var prev := Vector2(-1e9, -1e9)
		for k in pts.size():
			var p := _screen_point(cam, pts[k])
			if p.x > -1e8 and prev.x > -1e8 and Geometry2D.get_closest_point_to_segment(screen, prev, p).distance_to(screen) < 7.0:
				return _route_info(r.get("contact", {}), names)
			prev = p
	# Inside a ring of trouble.
	var at: Vector3 = main.pick(screen)
	if at != Vector3.ZERO:
		var planet_km := _planet_km()
		for p in so.get("problems", []):
			var stage: int = p["stage"]
			if stage != 1 and stage != 2:
				continue
			if at.angle_to(p["direction"]) * planet_km <= maxf(float(p["radius_km"]), 40.0):
				var lines: Array = ["%s people · food for %s" % [Part2Hud.num(p["people"]), Part2Hud.months(float(p["food_year"]))]]
				var cause := String(p.get("cause", ""))
				if cause != "":
					lines.append(cause)
				return {"icon": "hunger" if stage == 2 else "warning", "colour": HUNGER_MARK if stage == 2 else UiTheme.WARN,
					"title": "%s: %s" % ["Hunger" if stage == 2 else "Trouble coming", String(p.get("kind_name", "")).capitalize()],
					"lines": lines}
	return {}


func _route_info(c: Dictionary, names: Dictionary) -> Dictionary:
	if c.is_empty():
		return {}
	var a: String = names.get(int(c["a"]), "?")
	var b: String = names.get(int(c["b"]), "?")
	var state_i: int = clampi(int(c["state"]), 0, 2)
	var war: bool = c.get("war", false)
	var title: String = "War" if war else ["They have met", "Trade", "Raids"][state_i]
	var days := maxi(1, int(round(float(c["cost"]))))
	var lines: Array = ["%s and %s · %d %s apart" % [EonFilm._sentence(a), b, days, "day" if days == 1 else "days"]]
	var goods: Array = []
	if c.get("salt_ab", false):
		goods.append("salt to " + b)
	if c.get("salt_ba", false):
		goods.append("salt to " + a)
	if float(c.get("food_ab", 0.0)) >= 1.0:
		goods.append("food to " + b)
	if float(c.get("food_ba", 0.0)) >= 1.0:
		goods.append("food to " + a)
	if not goods.is_empty():
		lines.append(", ".join(goods))
	if int(c.get("threat", 0)) > 0:
		lines.append("Raiders may come")
	var colour := Color(1.0, 0.42, 0.32) if war or state_i == 2 else (Color(1.0, 0.82, 0.45) if state_i == 1 else UiTheme.MUTED)
	return {"icon": "war" if war else ["met", "trade", "raid"][state_i], "colour": colour, "title": title, "lines": lines}


# --- Sprint 9: a people drifting apart -------------------------------------------------------

var _drift: Array = []            # [{badge: Control, anchor: Vector3, info: Dictionary}]
var _drift_key := ""


# Villages out of touch with the rest of their people that already live
# differently get a mark over them: the parting sign beside what differs (a
# way of life, salt, a remembered habit). The pointer on it says since when.
func _sync_drift(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var drifting: Array = []
	for g in so.get("groups", []):
		if float(g.get("apart_since", -1.0)) >= 0.0 and float(g.get("diverged_since", -1.0)) >= 0.0:
			drifting.append(g)
	drifting.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
	# One mark a drifting cluster: the biggest village, none within 400 km of another.
	var leads: Array = []
	for g in drifting:
		var near := false
		for l in leads:
			near = near or (g["direction"] as Vector3).angle_to(l["direction"]) * _planet_km() < 400.0
		if not near:
			leads.append(g)
	var key := "%s|" % str(main.region_view.active)
	for g in leads:
		key += "%d:%d|" % [int(g["id"]), int(g["divergence"])]
	if key == _drift_key:
		return
	_drift_key = key
	for d in _drift:
		(d["badge"] as Node).queue_free()
	_drift.clear()
	var emerged: float = state.get("species", {}).get("emerged_years", 0.0)
	var names := {}
	var ways := {}
	for p in so.get("peoples", []):
		names[int(p["id"])] = String(p["name"])
		ways[int(p["id"])] = String(p.get("way_name", ""))
	var known: Array = _known()
	for g in leads:
		var bits: int = int(g["divergence"])
		var row := HBoxContainer.new()
		row.mouse_filter = Control.MOUSE_FILTER_IGNORE
		row.add_theme_constant_override("separation", 2)
		var col := people_colour(int(g["people"])).lightened(0.25)
		row.add_child(UiIcons.view("split", 20, col))
		if bits & 1:
			row.add_child(UiIcons.view(["forage", "farm", "herd"][clampi(int(g.get("way", 0)), 0, 2)], 20, col))
		if bits & 2:
			row.add_child(UiIcons.view("salt", 20, col))
		if bits & 4:
			row.add_child(UiIcons.view("village", 20, col))
		var panel := PanelContainer.new()
		panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var style := StyleBoxFlat.new()
		style.bg_color = Color(0.06, 0.06, 0.08, 0.8)
		style.border_color = Color(col, 0.8)
		style.set_border_width_all(1)
		style.set_corner_radius_all(12)
		style.set_content_margin_all(4)
		panel.add_theme_stylebox_override("panel", style)
		panel.add_child(row)
		_overlay.add_child(panel)
		var lines: Array = ["Out of touch with the rest of %s since year %d" % [names.get(int(g["people"]), "their people"),
			int(floor(float(g["apart_since"]) - emerged)) + 1]]
		var what: Array = []
		if bits & 1:
			what.append("their way of life")
		if bits & 2:
			what.append("their salt")
		if bits & 4:
			what.append("where they build")
		lines.append("Living differently (%s) since year %d" % [", ".join(what), int(floor(float(g["diverged_since"]) - emerged)) + 1])
		lines.append("The record (Y) tells of it")
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([g["direction"]]), _exaggeration(), main.region_view.active)
		_drift.append({"badge": panel, "anchor": placed[0] if placed.size() > 0 else (g["direction"] as Vector3),
			"info": {"icon": "split", "colour": col, "title": "Drifting apart", "lines": lines}})


# --- Sprint 9: war ---------------------------------------------------------------------------

var _war_lines: MeshInstance3D
var _war_badges: Array = []       # [{badge: Control, anchor: Vector3, info: Dictionary}]
var _war_key := ""
const WAR_RED := Color(1.0, 0.30, 0.24)


# While a war lasts: the land both peoples work (what they fight over) ringed
# in red, breathing; a mark at its middle with both peoples' colours. The
# ring shrinks as one side's villages leave. The pointer on the mark says
# since when, what it is fought over, the dead, and which side is stronger.
func _sync_war(state: Dictionary) -> void:
	if _war_lines == null:
		_war_lines = _line_instance("WarLines")
	var so: Dictionary = state.get("society", {})
	var wars: Array = []
	for c in so.get("contacts", []):
		if c.get("war", false) and c.get("current", true):
			wars.append(c)
	var band := zoom_band()
	var key := "%d|%.3f|" % [band, _exaggeration()]
	for c in wars:
		key += "%d-%d:%d:%d:%d:%d|" % [c["a"], c["b"], int(c["war_cells"]), int(c["war_seasons"]),
			int(float(c["war_deaths_a"]) / 50.0), int(float(c["war_deaths_b"]) / 50.0)]
	if key == _war_key:
		return
	_war_key = key
	for d in _war_badges:
		(d["badge"] as Node).queue_free()
	_war_badges.clear()
	if wars.is_empty():
		_war_lines.mesh = null
		return
	var known: Array = _known()
	var close: bool = main.region_view.active
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var lift := 90.0 * _exaggeration() / (_planet_km() * 1000.0)
	var w_km := 1.0 if band == 0 else (3.0 if band == 1 else 7.0)
	var emerged: float = state.get("species", {}).get("emerged_years", 0.0)
	var names := {}
	for p in so.get("peoples", []):
		names[int(p["id"])] = String(p["name"])
	for c in wars:
		var ea: PackedVector3Array = c.get("war_edge_a", PackedVector3Array())
		var eb: PackedVector3Array = c.get("war_edge_b", PackedVector3Array())
		var ein: PackedVector3Array = c.get("war_edge_inside", PackedVector3Array())
		var dirs := PackedVector3Array()
		for i in ea.size():
			dirs.append(ea[i].slerp(ein[i], 0.06))
			dirs.append(eb[i].slerp(ein[i], 0.06))
		var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, _exaggeration(), close)
		for i in ea.size():
			var a: Vector3 = placed[2 * i] + placed[2 * i].normalized() * lift
			var b: Vector3 = placed[2 * i + 1] + placed[2 * i + 1].normalized() * lift
			_ribbon(PackedVector3Array([a, b]), w_km * 2.0, Color(0.05, 0.02, 0.02, 0.7), verts, cols, false)
			_ribbon(PackedVector3Array([a, b]), w_km, WAR_RED, verts, cols, false)
		# The mark: crossed spears between the two peoples' colours.
		var row := HBoxContainer.new()
		row.mouse_filter = Control.MOUSE_FILTER_IGNORE
		row.add_theme_constant_override("separation", 4)
		for id in [int(c["a"]), int(c["b"])]:
			var sw := UiIcons.view("", 14)
			sw.fill = people_colour(id)
			sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			row.add_child(sw)
			if id == int(c["a"]):
				row.add_child(UiIcons.view("war", 24, WAR_RED))
		var panel := PanelContainer.new()
		panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var style := StyleBoxFlat.new()
		style.bg_color = Color(0.08, 0.03, 0.03, 0.88)
		style.border_color = WAR_RED
		style.set_border_width_all(2)
		style.set_corner_radius_all(14)
		style.set_content_margin_all(5)
		panel.add_theme_stylebox_override("panel", style)
		panel.add_child(row)
		_overlay.add_child(panel)
		var na: String = names.get(int(c["a"]), "?")
		var nb: String = names.get(int(c["b"]), "?")
		var sa: float = c.get("war_strength_a", 0.0)
		var sb: float = c.get("war_strength_b", 0.0)
		var front := "evenly matched on the shared land"
		if sa > 1.3 * sb:
			front = "%s are the stronger on the shared land" % na
		elif sb > 1.3 * sa:
			front = "%s are the stronger on the shared land" % nb
		var lines: Array = [
			"%s and %s, since year %d" % [EonFilm._sentence(na), nb, int(floor(float(c["war_since"]) - emerged)) + 1],
			"Fought over %d districts that feed %s (%d at first)" % [int(c["war_cells"]), Part2Hud.num(c["war_stake"]), int(c["war_cells_start"])],
			EonFilm._sentence(front),
			"Dead: %s of %s, %s of %s" % [Part2Hud.num(c["war_deaths_a"]), na, Part2Hud.num(c["war_deaths_b"]), nb],
		]
		if int(c["war_left_a"]) + int(c["war_left_b"]) > 0:
			lines.append("Villages left: %d of %s, %d of %s" % [int(c["war_left_a"]), na, int(c["war_left_b"]), nb])
		lines.append("The record (Y) tells how it began")
		var at: PackedVector3Array = main.sim.surface_points(known[0], known[1], PackedVector3Array([c["war_place"]]), _exaggeration(), close)
		_war_badges.append({"badge": panel, "anchor": at[0] if at.size() > 0 else (c["war_place"] as Vector3),
			"info": {"icon": "war", "colour": WAR_RED, "title": "War", "lines": lines}})
	_war_lines.mesh = _mesh_of(verts, cols)


# The ring breathes while the war lasts (still with reduced motion).
func _breathe_war() -> void:
	if _war_lines == null or _war_lines.mesh == null:
		return
	var mat: StandardMaterial3D = _war_lines.material_override
	var k := 1.0 if UiMotion.reduced() else 0.85 + 0.15 * sin(Time.get_ticks_msec() / 1000.0 * TAU * 0.6)
	mat.albedo_color = Color(1, 1, 1, k)
