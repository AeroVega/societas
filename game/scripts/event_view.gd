# Events on the planet (sprint 4, "the simulation you can see"; Reimagine
# Part One): the columns rising from erupting provinces, growing volcanoes and
# fresh strikes, the lava across them, and a body coming in: its streak, the
# flash, the shock, and the curtain of broken rock it throws out. Where each
# event is, how strongly it shows and which way the wind leans its column all
# come from the snapshot; this only draws them, and the crater, the ash and
# the haze are the simulation's own.
extends Node3D

const MAX_PUFFS := 560
const PUFFS := 7               # puffs up each column
const SEGMENTS := 16
# Column heights in globe radii. Facts: Laki's eruption columns reached about
# 13 km, which the globe's 30x relief exaggeration draws at 0.06 radii; the
# columns are drawn at 0.08 so they read at planet scale (a logged
# distortion). A strike's dust rises a little higher.
const ERUPTION_HEIGHT := 0.08
const STRIKE_HEIGHT := 0.09
const LEAN_PER_MS := 0.0035   # globe radii of lean at the top per m/s of wind
const GROW_S := 1.6            # a new column rises over this long
const MAX_VOLCANO_COLUMNS := 24
# A strike's column stands this long on screen and then thins away, even while time is stopped, so the
# crater under it can be seen. Its dust in the air is the simulation's, and stays as long as that says.
const STRIKE_COLUMN_S := 5.0
const STRIKE_THIN_S := 5.0
# How an impact looks, by its severity (ImpactPlan: 0 local, 1 regional, 2 continental, 3 global, 4 world-changing).
const ARRIVE_S := [1.1, 1.2, 1.4, 1.9, 2.4]
const STRIKE_S := [1.6, 2.2, 3.0, 4.4, 6.0]
const FLASH := [0.05, 0.09, 0.16, 0.34, 0.62]       # globe radii
const SHOCK_RAD := [0.05, 0.12, 0.30, 1.1, 3.0]     # how far the shock is drawn
const MELT_S := [3.0, 6.0, 9.0, 14.0, 20.0]         # the crater floor glows this long
const TRAIL := [Color(1.0, 0.72, 0.45), Color(1.0, 0.86, 0.62), Color(0.78, 0.9, 1.0)]  # stone, iron, ice
# Where a province's vents stand, as (bearing in radians, distance in km).
const VENTS := [Vector2(0.0, 0.0), Vector2(2.1, 150.0), Vector2(4.3, 190.0), Vector2(0.9, 240.0)]

var main: Node
var _columns: MultiMeshInstance3D
var _column_mat: ShaderMaterial
var _streak: MeshInstance3D
var _streak_mat: ShaderMaterial
var _flash: MeshInstance3D
var _flash_mat: ShaderMaterial
var _body: MeshInstance3D
var _curtain: MeshInstance3D
var _curtain_mat: ShaderMaterial
var _volcanoes: Array = []  # SimCore.get_craft's, read again when it changes
var _craft_key := -1
var _placed_relief := 0.0   # the drawn relief the columns were placed on
var _vent_cache := {}       # key|v|relief_q -> [dir, base, east, lean_per_grow, height, seed]
var _columns_ms := 0
var _lava_ms := 0
var _lava_sent_count := -1
var _lava_ages: Array = []
var _melt := {}             # a fresh crater's floor: {direction, reach_km, since_ms, seconds}
var _first_seen := {}       # event key -> msec the view first showed it (for the rise)
var _growing := false       # a column is still rising
var _events: Dictionary = {}
var _comet_t := -1.0        # seconds into an impact; -1 when none
var _comet_target := Vector3.UP
var _comet_from := Vector3.UP
var _comet_done: Callable
var _struck := false
var _severity := 2
var _crater_km := 100.0
var _heading := Vector2.ZERO   # the way it was going over the ground (east, north), longer the shallower



func setup(main_node: Node) -> void:
	main = main_node
	_column_mat = ShaderMaterial.new()
	_column_mat.shader = load("res://assets/shaders/plume.gdshader")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.use_custom_data = true
	var puff := QuadMesh.new()
	puff.size = Vector2(1, 1)
	mm.mesh = puff
	mm.instance_count = MAX_PUFFS
	mm.visible_instance_count = 0
	_columns = MultiMeshInstance3D.new()
	_columns.name = "Columns"
	_columns.multimesh = mm
	_columns.material_override = _column_mat
	_column_mat.render_priority = 1  # over the air shell and the rim: columns punch through the weather
	_columns.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_columns.custom_aabb = AABB(Vector3(-1.4, -1.4, -1.4), Vector3(2.8, 2.8, 2.8))
	add_child(_columns)

	_streak_mat = ShaderMaterial.new()
	_streak_mat.shader = load("res://assets/shaders/streak.gdshader")
	_streak = MeshInstance3D.new()
	_streak.name = "CometStreak"
	_streak.mesh = _strip_mesh()
	_streak.material_override = _streak_mat
	_streak.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_streak.custom_aabb = AABB(Vector3(-8, -8, -8), Vector3(16, 16, 16))
	_streak.visible = false
	add_child(_streak)

	# The flash: a soft glow that always faces the camera, the brightest
	# thing on screen for a moment.
	_flash_mat = ShaderMaterial.new()
	_flash_mat.shader = Shader.new()
	_flash_mat.shader.code = """shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;
uniform float alpha = 1.0;
uniform vec3 colour : source_color = vec3(1.0, 0.86, 0.66);
void vertex() {
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0], INV_VIEW_MATRIX[1], INV_VIEW_MATRIX[2], MODEL_MATRIX[3]);
	MODELVIEW_MATRIX[0] *= length(MODEL_MATRIX[0].xyz);
	MODELVIEW_MATRIX[1] *= length(MODEL_MATRIX[1].xyz);
}
void fragment() {
	float r = length(UV - 0.5) * 2.0;
	float glow = exp(-r * r * 9.0) * 2.2 + exp(-r * 5.0) * 0.6;
	ALBEDO = mix(colour, vec3(1.0), exp(-r * r * 30.0)) * glow * alpha * (1.0 - smoothstep(0.8, 1.0, r));
}
"""
	var quad := QuadMesh.new()
	quad.size = Vector2(2, 2)
	_flash = MeshInstance3D.new()
	_flash.name = "StrikeFlash"
	_flash.mesh = quad
	_flash.material_override = _flash_mat
	_flash.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_flash.custom_aabb = AABB(Vector3(-2, -2, -2), Vector3(4, 4, 4))
	_flash.visible = false
	add_child(_flash)

	# The body itself, for one big enough to see.
	var ball := SphereMesh.new()
	ball.radius = 1.0
	ball.height = 2.0
	ball.radial_segments = 24
	ball.rings = 12
	_body = MeshInstance3D.new()
	_body.name = "Impactor"
	_body.mesh = ball
	var bm := ShaderMaterial.new()
	bm.shader = load("res://assets/shaders/moon.gdshader")
	_body.material_override = bm
	_body.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_body.visible = false
	add_child(_body)

	_curtain_mat = ShaderMaterial.new()
	_curtain_mat.shader = load("res://assets/shaders/impact_curtain.gdshader")
	_curtain_mat.render_priority = 2
	_curtain = MeshInstance3D.new()
	_curtain.name = "EjectaCurtain"
	_curtain.mesh = _ring_mesh(160, 8)
	_curtain.material_override = _curtain_mat
	_curtain.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_curtain.custom_aabb = AABB(Vector3(-2, -2, -2), Vector3(4, 4, 4))
	_curtain.visible = false
	add_child(_curtain)


# A ring of quads for the ejecta curtain: UV.x once around, UV.y foot to lip.
func _ring_mesh(around: int, up: int) -> ArrayMesh:
	var verts := PackedVector3Array()
	var uvs := PackedVector2Array()
	var idx := PackedInt32Array()
	for i in around + 1:
		for k in up + 1:
			verts.append(Vector3(float(i) / around, float(k) / up, 0.0))
			uvs.append(Vector2(float(i) / around, float(k) / up))
	for i in around:
		for k in up:
			var a := i * (up + 1) + k
			idx.append_array([a, a + 1, a + up + 1, a + 1, a + up + 2, a + up + 1])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_INDEX] = idx
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# A strip from y = 0 to 1, x from -0.5 to 0.5, for columns and streaks.
func _strip_mesh() -> ArrayMesh:
	var verts := PackedVector3Array()
	var uvs := PackedVector2Array()
	var idx := PackedInt32Array()
	for i in SEGMENTS + 1:
		var y := pow(float(i) / SEGMENTS, 2.0)  # closest together at the head
		verts.append(Vector3(-0.5, y, 0.0))
		verts.append(Vector3(0.5, y, 0.0))
		uvs.append(Vector2(0.0, y))
		uvs.append(Vector2(1.0, y))
	for i in SEGMENTS:
		var a := 2 * i
		idx.append_array([a, a + 1, a + 2, a + 1, a + 3, a + 2])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_INDEX] = idx
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# The events of a new snapshot: which provinces erupt, which volcanoes are
# building and which strikes still show, and how strongly.
func sync(state: Dictionary) -> void:
	_events = state.get("events", {})
	_lava_ages.clear()
	for age in _events.get("ages", []):
		if age.get("erupting", false):
			_lava_ages.append({"direction": age["direction"], "shown": age["shown"], "reach_km": 480.0})  # the heart of a 700 km province
	# Part 2 has its own eruptions (Restless Ground), so its volcanoes stand quiet here.
	var key := -2 if state.get("locked", false) else int(state.get("shaping", {}).get("craft_serial", 0))
	if key != _craft_key:
		_craft_key = key
		_volcanoes.clear()
		if key != -2 and int(state.get("shaping", {}).get("volcanoes_active", 0)) > 0:
			for v in main.sim.get_craft().get("volcanoes", []):
				if v["active"]:
					_volcanoes.append(v)
			# The player's own first, then the biggest.
			_volcanoes.sort_custom(func(a, b):
				var mine_a: bool = int(a["source"]) == 0
				var mine_b: bool = int(b["source"]) == 0
				return mine_a if mine_a != mine_b else float(a["radius_km"]) > float(b["radius_km"]))
	_set_lava(true)
	_place_columns()


func _set_lava(force := false) -> void:
	var now := Time.get_ticks_msec()
	var lava := _lava_ages.duplicate()
	if not _melt.is_empty():
		var left := 1.0 - (now - int(_melt["since_ms"])) / (float(_melt["seconds"]) * 1000.0)
		if left <= 0.0:
			_melt = {}
		else:
			lava.push_front({"direction": _melt["direction"], "shown": left * left, "reach_km": _melt["reach_km"]})
	for v in _volcanoes:
		if lava.size() >= Globe.MAX_LAVA:
			break
		lava.append({"direction": v["direction"], "shown": 0.8, "reach_km": float(v["radius_km"]) * (0.45 if int(v["form"]) != 3 else 0.9)})
	if not force and lava.is_empty() and _lava_sent_count == 0:
		return
	_lava_sent_count = lava.size()
	_lava_ms = now
	main.globe.set_lava(lava)


func _place_columns() -> void:
	_columns_ms = Time.get_ticks_msec()
	var mm := _columns.multimesh
	var radius_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var radius_m := radius_km * 1000.0
	var ocean: float = main.state.get("params", {}).get("ocean_level_m", 0.0)
	var now := Time.get_ticks_msec()
	var reduced: bool = Game.settings.reduce_motion
	var n := 0
	var seen := {}
	var items := []
	_growing = false
	_placed_relief = main.globe.exaggeration_now
	# Close in the land is drawn with less of its relief raised; so are the columns.
	var near := clampf(_placed_relief / Globe.EXAGGERATION, 0.12, 1.0)
	for age in _events.get("ages", []):
		items.append({"dir": age["direction"], "shown": float(age["shown"]), "key": "age%.3f" % age["start_years"],
			"glow": 1.0 if age.get("erupting", false) else 0.0, "lean": 1.0, "tint": Color(0.15, 0.12, 0.10, 1.0), "height": ERUPTION_HEIGHT, "vents": VENTS})
	for k in _events.get("strikes", []):
		var size: float = [0.35, 0.6, 1.0, 1.7, 2.6][clampi(int(k.get("severity", 2)), 0, 4)]
		var key := "strike%.3f%s" % [k["years"], k["direction"]]
		var age_s := (now - int(_first_seen.get(key, now))) / 1000.0
		var left := 1.0 - smoothstep(STRIKE_COLUMN_S, STRIKE_COLUMN_S + STRIKE_THIN_S, age_s)
		_growing = _growing or left > 0.0
		seen[key] = true
		if left <= 0.0:
			continue
		items.append({"dir": k["direction"], "shown": float(k["shown"]) * left, "key": key,
			"glow": 0.0, "lean": 1.6, "tint": Color(0.36, 0.34, 0.32, size), "height": STRIKE_HEIGHT * sqrt(size), "vents": [Vector2.ZERO]})
	for i in mini(_volcanoes.size(), MAX_VOLCANO_COLUMNS):
		var v: Dictionary = _volcanoes[i]
		var size := clampf(float(v["radius_km"]) / 130.0, 0.16, 0.85)
		# The player's own volcano builds in one great eruption; the planet's smoke quietly between theirs.
		var mine := int(v["source"]) == 0
		items.append({"dir": v["direction"], "shown": 0.85 if mine else 0.34, "key": "volcano%d" % int(v["id"]), "glow": 1.0 if mine else 0.5,
			"lean": 3.2, "tint": Color(0.17, 0.145, 0.13, size) if mine else Color(0.42, 0.40, 0.38, size * 0.6),
			"height": ERUPTION_HEIGHT * sqrt(size) * (0.7 if mine else 0.4), "vents": [Vector2.ZERO]})
	var relief_q := roundi(_placed_relief * 100.0)
	var alive_vents := {}
	for item in items:
		var key: String = item["key"]
		seen[key] = true
		if not _first_seen.has(key):
			_first_seen[key] = now
		var grow := 1.0 if reduced else clampf((now - int(_first_seen[key])) / (GROW_S * 1000.0), 0.0, 1.0)
		_growing = _growing or grow < 1.0
		grow = 1.0 - pow(1.0 - grow, 3.0)
		var centre: Vector3 = (item["dir"] as Vector3).normalized()
		var vents: Array = item["vents"]
		var tint: Color = item["tint"]
		var tint_a := tint.a
		tint.a *= near
		var item_shown := float(item["shown"])
		var item_glow := float(item["glow"])
		for v in vents.size():
			if n + PUFFS > MAX_PUFFS:
				break
			var vkey := "%s|%d|%d" % [key, v, relief_q]
			alive_vents[vkey] = true
			var cached: Array = _vent_cache.get(vkey, [])
			var dir: Vector3
			var base: Vector3
			var east: Vector3
			var lean: Vector3
			var height: float
			var seed: float
			if cached.is_empty():
				var vent: Vector2 = vents[v]
				dir = _offset(centre, vent.x + hash(key) % 7, vent.y / radius_km)
				var info: Dictionary = main.sim.cell_info(main.sim.cell_at(dir))
				var ground := maxf(main.sim.ground_height_m(dir), ocean)
				base = dir * (1.0 + _placed_relief * ground / radius_m)
				east = Vector3.UP.cross(dir)
				east = east.normalized() if east.length() > 1e-4 else Vector3.RIGHT
				var north := dir.cross(east)
				var wind := Vector2(float(info.get("wind_east_ms", 0.0)), float(info.get("wind_north_ms", 0.0)))
				lean = (east * wind.x + north * wind.y) * LEAN_PER_MS * near * float(item["lean"]) * tint_a
				height = float(item["height"]) * near * (1.0 if v == 0 else 0.7 + 0.1 * v)
				seed = float(v) * 3.1 + float(hash(key) % 97) * 0.37
				_vent_cache[vkey] = [dir, base, east, lean, height, seed]
			else:
				dir = cached[0]
				base = cached[1]
				east = cached[2]
				lean = cached[3]
				height = cached[4]
				seed = cached[5]
			var basis := Basis(lean * grow, dir * height * grow, east)
			# Linear colours: ash a dark warm grey-brown, a strike's dust and steam paler. The alpha is the puffs' size.
			for k in PUFFS:
				mm.set_instance_transform(n, Transform3D(basis, base))
				mm.set_instance_custom_data(n, Color(item_shown, seed + k * 0.71, float(k) / (PUFFS - 1), item_glow))
				mm.set_instance_color(n, tint)
				n += 1
	mm.visible_instance_count = n
	for key in _first_seen.keys():
		if not seen.has(key):
			_first_seen.erase(key)
	for vkey in _vent_cache.keys():
		if not alive_vents.has(vkey):
			_vent_cache.erase(vkey)


# A direction `angle_rad` away from `centre`, toward the bearing `bearing`.
static func _offset(centre: Vector3, bearing: float, angle_rad: float) -> Vector3:
	if angle_rad <= 0.0:
		return centre
	var east := Vector3.UP.cross(centre)
	east = east.normalized() if east.length() > 1e-4 else Vector3.RIGHT
	var north := centre.cross(east)
	var toward := (east * cos(bearing) + north * sin(bearing)).normalized()
	return (centre * cos(angle_rad) + toward * sin(angle_rad)).normalized()


# Stops an impact on its way in (a new or loaded planet).
func cancel_comet() -> void:
	_comet_t = -1.0
	_struck = true
	_melt = {}
	_craft_key = -1
	_volcanoes.clear()
	_first_seen.clear()
	_vent_cache.clear()
	_columns_ms = 0
	_lava_ms = 0
	_lava_sent_count = -1
	_events.clear()
	_lava_ages.clear()
	_growing = false
	if _columns != null and _columns.multimesh != null:
		_columns.multimesh.visible_instance_count = 0
		_columns.visible = false
	for part in [_streak, _flash, _body, _curtain]:
		part.visible = false
	if main and main.globe:
		main.globe.set_shock(Vector3.UP, 0.0, 0.0)
		main.globe.set_lava([])


func comet_in_flight() -> bool:
	return _comet_t >= 0.0 and not _struck


# An icy comet, as the older scripts throw it.
func launch_comet(target: Vector3, on_strike: Callable) -> void:
	launch_impact(target, {"kind": 2, "diameter_km": 6.0}, {"severity": 2, "crater_km": 110.0}, on_strike)


# A body comes in from space toward `target` along its own path; when it
# lands, `on_strike` sends the act to the simulation, so the flash, the crater
# and the dust follow at once. `order` is the act's (SimCore.shape, "impact")
# and `plan` what it will do (SimCore.plan_impact).
func launch_impact(target: Vector3, order: Dictionary, plan: Dictionary, on_strike: Callable) -> void:
	if comet_in_flight():
		_comet_done.call()  # the one before lands at once
	_comet_target = target.normalized()
	_severity = clampi(int(plan.get("severity", 2)), 0, 4)
	_crater_km = float(plan.get("crater_km", 100.0))
	var east := Vector3.UP.cross(_comet_target)
	east = east.normalized() if east.length() > 1e-4 else Vector3.RIGHT
	var north := _comet_target.cross(east)
	var way: Vector3
	var steep := deg_to_rad(float(order.get("angle_deg", 45.0)))
	if order.has("heading"):
		var h := float(order["heading"])
		way = east * cos(h) + north * sin(h)
	else:
		# No path of its own: across the view, so its streak shows.
		var right: Vector3 = main.rig.camera.global_transform.basis.x
		way = right - _comet_target * right.dot(_comet_target)
		way = way.normalized() if way.length() > 1e-3 else east
		steep = deg_to_rad(20.0)
	_comet_from = (_comet_target * sin(steep) - way * cos(steep)).normalized()
	_heading = Vector2(way.dot(east), way.dot(north)) * smoothstep(deg_to_rad(50.0), deg_to_rad(12.0), steep)
	_comet_done = on_strike
	_comet_t = 0.0
	_struck = false
	var kind := clampi(int(order.get("kind", 0)), 0, 2)
	_streak_mat.set_shader_parameter("colour", TRAIL[kind])
	var radius_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	# Drawn four times its size, or nothing a player can throw would be seen coming.
	var size := 4.0 * 0.5 * float(order.get("diameter_km", 10.0)) / radius_km
	_body.scale = Vector3.ONE * size
	_body.set_meta("seen", size > 0.012)
	(_body.material_override as ShaderMaterial).set_shader_parameter("tint", [Color(0.55, 0.47, 0.40), Color(0.46, 0.44, 0.45), Color(0.80, 0.87, 0.92)][kind])


func advance(delta: float, flow_time: float, sun: Vector3, day_night: float, reduced: bool) -> void:
	# Columns belong to True colour, like the air shell; data views show the ground.
	_columns.visible = main.globe.overlay == 0 and _columns.multimesh.visible_instance_count > 0
	if _columns.visible:
		_column_mat.set_shader_parameter("flow_time", flow_time)
		_column_mat.set_shader_parameter("sun_dir", sun)
		_column_mat.set_shader_parameter("day_night", day_night)
		_column_mat.set_shader_parameter("drift", 0.0 if reduced else 1.0)
	if _body.visible:
		(_body.material_override as ShaderMaterial).set_shader_parameter("sun_dir", sun)
	if _curtain.visible:
		_curtain_mat.set_shader_parameter("day", lerpf(1.0, smoothstep(-0.15, 0.2, _comet_target.dot(sun)), day_night))
	var relief_changed: bool = not _events.is_empty() and absf(main.globe.exaggeration_now - _placed_relief) > 0.5
	var now_ms := Time.get_ticks_msec()
	if relief_changed or (_growing and now_ms - _columns_ms >= 33):
		_place_columns()  # new columns rise over GROW_S (30 Hz while growing is smooth and cheap)
	if not _melt.is_empty() and now_ms - _lava_ms >= 50:
		_set_lava(true)
	if _comet_t >= 0.0:
		_comet_t += delta
		_animate_comet(_comet_t)


func _animate_comet(t: float) -> void:
	var target := _comet_target
	var arrive: float = ARRIVE_S[_severity]
	var small: float = [0.35, 0.55, 1.0, 1.7, 2.6][_severity]
	if t < arrive:
		var k := t / arrive
		k = k * k  # it falls in faster and faster
		var head := target * 1.005 + _comet_from * (3.2 * (1.0 - k))
		_streak.visible = true
		_streak_mat.set_shader_parameter("head", head)
		_streak_mat.set_shader_parameter("tail", head + _comet_from * (0.5 + 1.1 * k))
		_streak_mat.set_shader_parameter("width", (0.03 + 0.03 * k) * sqrt(small))
		_streak_mat.set_shader_parameter("brightness", 1.2 + 1.6 * k)
		_body.visible = _body.get_meta("seen", false)
		_body.position = head
		return
	_streak.visible = false
	_body.visible = false
	if not _struck:
		_struck = true
		_melt = {"direction": target, "reach_km": maxf(_crater_km * 0.42, 12.0), "since_ms": Time.get_ticks_msec(), "seconds": MELT_S[_severity]}
		if _comet_done.is_valid():
			_comet_done.call()
	var st := t - arrive
	var lasts: float = STRIKE_S[_severity]
	if st < lasts:
		var k := st / lasts
		var burst := 1.0 - pow(1.0 - minf(k / 0.22, 1.0), 3.0)
		_flash.visible = k < 0.55
		_flash.position = target * 1.02
		_flash.scale = Vector3.ONE * float(FLASH[_severity]) * (0.35 + burst)
		_flash_mat.set_shader_parameter("alpha", pow(clampf(1.0 - k / 0.55, 0.0, 1.0), 1.4) * (1.0 + 0.4 * _severity) * Game.flash_share())
		main.globe.set_shock(target, 0.008 + float(SHOCK_RAD[_severity]) * (1.0 - pow(1.0 - k, 1.8)), clampf(1.0 - k, 0.0, 1.0) * 0.8 * Game.flash_share())
		# The curtain runs out about two and a half crater radii beyond the rim, leaning over as it goes.
		var radius_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
		var rim := maxf(0.5 * _crater_km / radius_km, 0.006)
		var out := 1.0 - pow(1.0 - k, 2.2)
		_curtain.visible = true
		_curtain_mat.set_shader_parameter("centre", target)
		_curtain_mat.set_shader_parameter("foot", rim * (0.25 + 2.9 * out))
		_curtain_mat.set_shader_parameter("lip", rim * (0.55 + 4.3 * out))
		_curtain_mat.set_shader_parameter("height", minf(rim * 3.4, 0.42) * sin(PI * minf(pow(k, 0.55), 1.0)) * clampf(main.globe.exaggeration_now / Globe.EXAGGERATION, 0.35, 1.0))
		_curtain_mat.set_shader_parameter("heat", pow(1.0 - k, 2.0) * 1.5 * Game.flash_share())
		_curtain_mat.set_shader_parameter("shown", smoothstep(0.0, 0.05, k) * (1.0 - smoothstep(0.55, 1.0, k)))
		_curtain_mat.set_shader_parameter("downrange", _heading)
	else:
		_flash.visible = false
		_curtain.visible = false
		main.globe.set_shock(target, 0.0, 0.0)
		_comet_t = -1.0
