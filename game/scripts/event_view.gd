# Events on the planet (sprint 4, "the simulation you can see"): the columns
# rising from erupting provinces and fresh comet strikes, the lava across a
# province, and a comet's streak, strike and shock. Where each event is, how
# strongly it shows and which way the wind leans its column all come from
# the snapshot; this only draws them. The ash and haze they put in the air
# are the simulation's own fields, drawn by the globe's air shell.
extends Node3D

const MAX_PUFFS := 320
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
const COMET_ARRIVE_S := 1.3
const STRIKE_S := 1.6
# Where a province's vents stand, as (bearing in radians, distance in km).
const VENTS := [Vector2(0.0, 0.0), Vector2(2.1, 150.0), Vector2(4.3, 190.0), Vector2(0.9, 240.0)]

var main: Node
var _columns: MultiMeshInstance3D
var _column_mat: ShaderMaterial
var _streak: MeshInstance3D
var _streak_mat: ShaderMaterial
var _flash: MeshInstance3D
var _flash_mat: ShaderMaterial
var _ejecta: MultiMeshInstance3D
var _first_seen := {}       # event key -> msec the view first showed it (for the rise)
var _growing := false       # a column is still rising
var _events: Dictionary = {}
var _comet_t := -1.0        # seconds into the comet animation; -1 when none
var _comet_target := Vector3.UP
var _comet_from := Vector3.UP
var _comet_side := Vector3.RIGHT
var _comet_done: Callable
var _struck := false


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

	var em := MultiMesh.new()
	em.transform_format = MultiMesh.TRANSFORM_3D
	em.use_colors = true
	var bit := SphereMesh.new()
	bit.radius = 0.0045
	bit.height = 0.009
	bit.radial_segments = 5
	bit.rings = 3
	em.mesh = bit
	em.instance_count = 56
	_ejecta = MultiMeshInstance3D.new()
	_ejecta.name = "Ejecta"
	_ejecta.multimesh = em
	var dmat := StandardMaterial3D.new()
	dmat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	dmat.vertex_color_use_as_albedo = true
	_ejecta.material_override = dmat
	_ejecta.visible = false
	add_child(_ejecta)


# A strip from y = 0 to 1, x from -0.5 to 0.5, for columns and streaks.
func _strip_mesh() -> ArrayMesh:
	var verts := PackedVector3Array()
	var uvs := PackedVector2Array()
	var idx := PackedInt32Array()
	for i in SEGMENTS + 1:
		var y := float(i) / SEGMENTS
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


# The events of a new snapshot: which provinces erupt and which strikes
# still show, and how strongly.
func sync(state: Dictionary) -> void:
	_events = state.get("events", {})
	var lava := []
	for age in _events.get("ages", []):
		if age.get("erupting", false):
			lava.append(age)
	main.globe.set_lava(lava)
	_place_columns()


func _place_columns() -> void:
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
	for age in _events.get("ages", []):
		items.append({"dir": age["direction"], "shown": float(age["shown"]), "key": "age%.3f" % age["start_years"],
			"glow": 1.0 if age.get("erupting", false) else 0.0, "strike": false})
	for k in _events.get("strikes", []):
		items.append({"dir": k["direction"], "shown": float(k["shown"]), "key": "strike%.3f" % k["years"],
			"glow": 0.0, "strike": true})
	for item in items:
		var key: String = item["key"]
		seen[key] = true
		if not _first_seen.has(key):
			_first_seen[key] = now
		var grow := 1.0 if reduced else clampf((now - int(_first_seen[key])) / (GROW_S * 1000.0), 0.0, 1.0)
		_growing = _growing or grow < 1.0
		grow = 1.0 - pow(1.0 - grow, 3.0)
		var centre: Vector3 = (item["dir"] as Vector3).normalized()
		var vents: Array = [Vector2.ZERO] if item["strike"] else VENTS
		for v in vents.size():
			if n + PUFFS > MAX_PUFFS:
				break
			var vent: Vector2 = vents[v]
			var dir := _offset(centre, vent.x + hash(key) % 7, vent.y / radius_km)
			var cell: int = main.sim.cell_at(dir)
			var info: Dictionary = main.sim.cell_info(cell)
			var ground := maxf(float(info.get("elevation_m", 0.0)), ocean)
			var base := dir * (1.0 + Globe.EXAGGERATION * ground / radius_m)
			var east := Vector3.UP.cross(dir)
			east = east.normalized() if east.length() > 1e-4 else Vector3.RIGHT
			var north := dir.cross(east)
			var wind := Vector2(float(info.get("wind_east_ms", 0.0)), float(info.get("wind_north_ms", 0.0)))
			var lean := (east * wind.x + north * wind.y) * LEAN_PER_MS
			var height: float = (STRIKE_HEIGHT if item["strike"] else ERUPTION_HEIGHT) * (1.0 if v == 0 else 0.7 + 0.1 * v)
			var basis := Basis(lean * grow, dir * height * grow, east)
			# Linear colours: ash a dark warm grey-brown, a strike's dust and steam paler.
			var tint := Color(0.36, 0.34, 0.32) if item["strike"] else Color(0.15, 0.12, 0.10)
			var seed := float(v) * 3.1 + float(hash(key) % 97) * 0.37
			for k in PUFFS:
				mm.set_instance_transform(n, Transform3D(basis, base))
				mm.set_instance_custom_data(n, Color(float(item["shown"]), seed + k * 0.71, float(k) / (PUFFS - 1),
					float(item["glow"])))
				mm.set_instance_color(n, tint)
				n += 1
	mm.visible_instance_count = n
	for key in _first_seen.keys():
		if not seen.has(key):
			_first_seen.erase(key)


# A direction `angle_rad` away from `centre`, toward the bearing `bearing`.
static func _offset(centre: Vector3, bearing: float, angle_rad: float) -> Vector3:
	if angle_rad <= 0.0:
		return centre
	var east := Vector3.UP.cross(centre)
	east = east.normalized() if east.length() > 1e-4 else Vector3.RIGHT
	var north := centre.cross(east)
	var toward := (east * cos(bearing) + north * sin(bearing)).normalized()
	return (centre * cos(angle_rad) + toward * sin(angle_rad)).normalized()


# Stops a comet animation without striking (a new or loaded planet).
func cancel_comet() -> void:
	_comet_t = -1.0
	_struck = true
	_streak.visible = false
	_flash.visible = false
	_ejecta.visible = false
	if main and main.globe:
		main.globe.set_shock(Vector3.UP, 0.0, 0.0)


func comet_in_flight() -> bool:
	return _comet_t >= 0.0 and not _struck


# A comet comes in from space toward `target`, crossing the view so its
# streak shows; when it lands, `on_strike` sends the act to the simulation,
# so the flash, the crater and the dust follow at once.
func launch_comet(target: Vector3, on_strike: Callable) -> void:
	if comet_in_flight():
		_comet_done.call()  # the one before lands at once
	_comet_target = target.normalized()
	var right: Vector3 = main.rig.camera.global_transform.basis.x
	var side := (right - _comet_target * right.dot(_comet_target))
	_comet_side = side.normalized() if side.length() > 1e-3 else Vector3.UP.cross(_comet_target).normalized()
	var a := deg_to_rad(70.0)  # a shallow path, so the streak sweeps across the view
	_comet_from = (_comet_target * cos(a) - _comet_side * sin(a)).normalized()
	_comet_done = on_strike
	_comet_t = 0.0
	_struck = false


func advance(delta: float, flow_time: float, sun: Vector3, day_night: float, reduced: bool) -> void:
	# Columns belong to True colour, like the air shell; data views show the ground.
	_columns.visible = main.globe.overlay == 0
	_column_mat.set_shader_parameter("flow_time", flow_time)
	_column_mat.set_shader_parameter("sun_dir", sun)
	_column_mat.set_shader_parameter("day_night", day_night)
	_column_mat.set_shader_parameter("drift", 0.0 if reduced else 1.0)
	if _growing:
		_place_columns()  # new columns rise over GROW_S
	if _comet_t >= 0.0:
		_comet_t += delta
		_animate_comet(_comet_t)


func _animate_comet(t: float) -> void:
	var target := _comet_target
	var arrive := COMET_ARRIVE_S
	if t < arrive:
		var k := t / arrive
		k = k * k  # it falls in faster and faster
		var head := target * 1.005 + _comet_from * (3.2 * (1.0 - k))
		_streak.visible = true
		_streak_mat.set_shader_parameter("head", head)
		_streak_mat.set_shader_parameter("tail", head + _comet_from * (0.5 + 1.1 * k))
		_streak_mat.set_shader_parameter("width", 0.035 + 0.03 * k)
		_streak_mat.set_shader_parameter("brightness", 1.2 + 1.6 * k)
	else:
		_streak.visible = false
		if not _struck:
			_struck = true
			if _comet_done.is_valid():
				_comet_done.call()
	var st := t - arrive
	if st >= 0.0 and st < STRIKE_S:
		var k := st / STRIKE_S
		# The flash, the shock racing out over the surface, and glowing ejecta.
		_flash.visible = st < 0.8
		_flash.position = target * 1.02
		_flash.scale = Vector3.ONE * (0.03 + 0.12 * (1.0 - pow(1.0 - minf(st / 0.3, 1.0), 3.0)))
		_flash_mat.set_shader_parameter("alpha", clampf(1.0 - st / 0.8, 0.0, 1.0))
		main.globe.set_shock(target, 0.01 + 0.16 * (1.0 - pow(1.0 - k, 2.0)), clampf(1.0 - k, 0.0, 1.0) * 0.9)
		_ejecta.visible = true
		var mm := _ejecta.multimesh
		var rng := RandomNumberGenerator.new()
		rng.seed = 7
		var east := _comet_side
		var north := target.cross(east)
		for i in mm.instance_count:
			var ang := rng.randf() * TAU
			var out := rng.randf_range(0.04, 0.14)
			var up_v := rng.randf_range(0.06, 0.16)
			var horiz := (east * cos(ang) + north * sin(ang)) * out * k
			var rise := up_v * k - 0.14 * k * k
			mm.set_instance_transform(i, Transform3D(Basis.IDENTITY, target * (1.01 + maxf(rise, 0.0)) + horiz))
			var glow := 1.0 - k
			mm.set_instance_color(i, Color(0.45 + 0.55 * glow, 0.38 + 0.3 * glow, 0.32 + 0.05 * glow))
	elif st >= STRIKE_S:
		_flash.visible = false
		_ejecta.visible = false
		main.globe.set_shock(target, 0.0, 0.0)
		_comet_t = -1.0
