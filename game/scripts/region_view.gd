# The close-up view of the land the species knows (sprint 5): an oblique
# camera near the ground over a detailed patch of terrain. The core builds the
# patch (SimCore.get_region_mesh) only over the discovered disc, with seeded
# detail that depends only on the place, so it is the same on every visit.
# Beyond it the globe stays at its own detail, dimmed under the haze of the
# unknown (globe_common: region_haze). It only displays; the simulation runs
# on the globe's cells as before.
class_name RegionView
extends Node3D

const EXAGGERATION := 12.0     # relief close up (the globe uses 30 from orbit)
const TILE_QUADS := 44
const SIDE := 220               # vertices across the patch
const MIN_DIST := 0.0028        # walking-height camera distance from the pivot, globe radii
const MAX_DIST := 0.14
const MIN_TILT := deg_to_rad(12.0)
const MAX_TILT := deg_to_rad(80.0)
const BLEND_S := 3.2            # the glide down from orbit

var main: Node
var camera: Camera3D
var active := false
var center := Vector3.UP        # the homeland (unit vector, Godot frame)
var radius_km := 350.0
var target := Vector3.UP        # what the camera looks at (unit vector)
var heading := 0.0              # 0 looks north
var tilt := deg_to_rad(36.0)    # above the horizon
var dist := 0.07
var _target_dist := 0.07
var _terrain: Node3D
var _tiles: Array[MeshInstance3D] = []
var _tile_indices := {}
var _material: ShaderMaterial
var _interior_material: ShaderMaterial
var _built_for := ""            # what the patch was built from (centre, radius, grid)
var _task := -1                 # a grown patch being built on a worker thread
var _task_key := ""
var _task_radius := 0.0
var _task_side := 0
var side := 0                   # vertices across the installed patch (sprint 11)
var _task_arrays: Array = []
var _task_generation := 0
var _rebuild_wanted := false    # a rebuild asked for while the worker was busy
var _pivot := Vector3.ZERO       # the ground under the camera's target, and what it was found for
var _pivot_key := ""
var _generation := 0            # bumped by forget(): a new or loaded planet
var _blend := 1.0
var _blend_from := Transform3D.IDENTITY
var _rain_nodes: Array[CPUParticles3D] = []
var _rain_shown: Array = []
var mesh_vertex_count := 0
var _ground_serial := -1        # GroundKind.serial last bound to the terrain materials
var _ground_bound := false        # the kinds are bound to the globe (Low still draws it plain)
var _ground_version := -1       # the snapshot version last offered to GroundKind.request


func setup(main_node: Node) -> void:
	main = main_node
	camera = Camera3D.new()
	camera.name = "RegionCamera"
	camera.fov = 40.0
	camera.near = 0.0002
	camera.far = 100.0
	add_child(camera)
	_material = ShaderMaterial.new()
	_material.shader = _terrain_shader()
	_interior_material = ShaderMaterial.new()
	_interior_material.shader = _interior_terrain_shader()
	_terrain = Node3D.new()
	_terrain.name = "Homeland"
	_terrain.hide()
	add_child(_terrain)
	main.globe.add_surface_material(_material)
	main.globe.add_surface_material(_interior_material)
	Game.settings_changed.connect(_on_settings_changed)


# A Richer Landscape: the Low preset draws the ground as before the sprint,
# from a build of the terrain shader without the new paths (region_plain), so
# they cost nothing there. Both builds read the same uniforms, so swapping the
# shader on the one material keeps every bound value.
func _terrain_shader() -> Shader:
	if GraphicsQuality.level() == GraphicsQuality.LOW:
		return load("res://assets/shaders/region_plain.gdshader")
	return load("res://assets/shaders/region.gdshader")


func _interior_terrain_shader() -> Shader:
	if GraphicsQuality.level() == GraphicsQuality.LOW:
		return load("res://assets/shaders/region_plain_interior.gdshader")
	return load("res://assets/shaders/region_interior.gdshader")


func _on_settings_changed() -> void:
	var shader := _terrain_shader()
	if _material.shader != shader:
		_material.shader = shader
	var interior := _interior_terrain_shader()
	if _interior_material.shader != interior:
		_interior_material.shader = interior
	_apply_globe_ground()


# The globe draws the ground kinds from far off (its vertices work out the bare
# ground's colour) once they are bound; Low keeps the plain ground there too.
func _apply_globe_ground() -> void:
	var on := _ground_bound and GraphicsQuality.level() != GraphicsQuality.LOW
	main.globe._set_surface("ground_on", 1.0 if on else 0.0)


# Peoples You Can Tell Apart: each people's colours and field style, read by the ground (people_look.gd).
func set_people_look(tex: Texture2D) -> void:
	for m in [_material, _interior_material]:
		m.set_shader_parameter("people_look", tex)
		m.set_shader_parameter("people_on", 1.0)


func set_tree_density(density: PackedFloat32Array) -> void:
	for m in [_material, _interior_material]:
		m.set_shader_parameter("tree_density", density)


func set_deciduous_share(_share: PackedFloat32Array) -> void:
	pass


func set_scenery_handoffs(forest_km: Vector2, boulder_km: Vector2) -> void:
	for m in [_material, _interior_material]:
		m.set_shader_parameter("forest_handoff_km", forest_km)
		m.set_shader_parameter("boulder_handoff_km", boulder_km)


func set_society_season(season: float) -> void:
	for m in [_material, _interior_material]:
		m.set_shader_parameter("society_season", season)


func set_river_mask(mask: RiverMask) -> void:
	mask.upload_to(_material)
	mask.upload_to(_interior_material)


func set_river_state(state: ImageTexture) -> void:
	for m in [_material, _interior_material]:
		m.set_shader_parameter("river_reach_data", state)


func set_river_flow_time(time: float) -> void:
	for m in [_material, _interior_material]:
		m.set_shader_parameter("river_flow_time", time)


# Builds the patch for the species' homeland, if it is not built already.
# Returns whether a patch exists. The known land grows as the people spread
# (sprint 6); the patch follows it in steps of 100 km, finer as it grows. A
# grown patch is built on a worker thread and swapped in when ready, so the
# view never stalls for it; the first is built at once.
func build(state: Dictionary) -> bool:
	var sp: Dictionary = state.get("species", {})
	if not sp.get("present", false):
		return false
	var dir: Vector3 = sp["direction"]
	var want := maxf(350.0, ceil(float(sp.get("region_km", 350.0)) / 100.0) * 100.0)
	# Sprint 12: the graphics preset scales the patch's vertices (High as before).
	var detail: float = GraphicsQuality.value("region_detail")
	var across := clampi(int(SIDE * sqrt(want / 350.0) * detail), int(SIDE * detail), int(400 * detail))
	# Sprint 10: the land's serial too, so reshaped ground shows close up.
	var land_serial: int = int(state.get("society", {}).get("land_serial", 0))
	var key := "%s|%.1f|%d|%d|%d" % [str(dir), want, state.get("grid_generation", -1), land_serial, across]
	if key == _built_for and not _tiles.is_empty():
		return true
	var grid_tail := "|%d|" % state.get("grid_generation", -1)
	var same_land := not _tiles.is_empty() and _built_for.begins_with(str(dir) + "|") and _built_for.contains(grid_tail)
	if same_land:
		if _task >= 0:
			_rebuild_wanted = _task_key != key  # built when this one finishes
		else:
			_task_key = key
			_task_radius = want
			_task_side = across
			_task_generation = _generation
			_task = WorkerThreadPool.add_task(func(): _task_arrays = main.sim.get_region_mesh(dir, want, across, EXAGGERATION))
		return true
	center = dir
	radius_km = want
	if not _install(main.sim.get_region_mesh(center, radius_km, across, EXAGGERATION), key, across):
		return false
	side = across
	main.sim.set_region_patch(center, radius_km, side)  # sprint 11: things stand on the mesh as drawn
	return true


func _install(arrays: Array, key: String, across: int) -> bool:
	var source: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX] if arrays[Mesh.ARRAY_VERTEX] != null else PackedVector3Array()
	if across < 2 or source.size() != across * across:
		return false
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var custom0: PackedFloat32Array = arrays[Mesh.ARRAY_CUSTOM0]
	var custom1: PackedFloat32Array = arrays[Mesh.ARRAY_CUSTOM1]
	var flags := (Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT) | \
		(Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM1_SHIFT)
	# Share border vertices and normals from the original patch. Each tile has
	# its own bounds, so Godot can cull colour and shadow passes independently.
	var used := 0
	var inv_span := 2.0 / float(across - 1)
	for y in range(0, across - 1, TILE_QUADS):
		var height := mini(TILE_QUADS, across - 1 - y) + 1
		var y0 := float(y) * inv_span - 1.0
		var y1 := float(y + height - 1) * inv_span - 1.0
		var min_y := 0.0 if (y0 <= 0.0 and y1 >= 0.0) else minf(absf(y0), absf(y1))
		var max_y := maxf(absf(y0), absf(y1))
		for x in range(0, across - 1, TILE_QUADS):
			var width := mini(TILE_QUADS, across - 1 - x) + 1
			var x0 := float(x) * inv_span - 1.0
			var x1 := float(x + width - 1) * inv_span - 1.0
			var min_x := 0.0 if (x0 <= 0.0 and x1 >= 0.0) else minf(absf(x0), absf(x1))
			var max_x := maxf(absf(x0), absf(x1))
			var min_r := sqrt(min_x * min_x + min_y * min_y)
			var max_r := sqrt(max_x * max_x + max_y * max_y)
			var vertices := PackedVector3Array()
			var tile_normals := PackedVector3Array()
			var tile_c0 := PackedFloat32Array()
			var tile_c1 := PackedFloat32Array()
			for row in range(y, y + height):
				var start := row * across + x
				var end := start + width
				vertices.append_array(source.slice(start, end))
				tile_normals.append_array(normals.slice(start, end))
				tile_c0.append_array(custom0.slice(4 * start, 4 * end))
				tile_c1.append_array(custom1.slice(4 * start, 4 * end))
			var data := []
			data.resize(Mesh.ARRAY_MAX)
			data[Mesh.ARRAY_VERTEX] = vertices
			data[Mesh.ARRAY_NORMAL] = tile_normals
			data[Mesh.ARRAY_CUSTOM0] = tile_c0
			data[Mesh.ARRAY_CUSTOM1] = tile_c1
			data[Mesh.ARRAY_INDEX] = _indices_for(width, height)
			var mesh := ArrayMesh.new()
			mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, data, [], {}, flags)
			if used == _tiles.size():
				var tile := MeshInstance3D.new()
				_terrain.add_child(tile)
				_tiles.append(tile)
			var tile_inst := _tiles[used]
			tile_inst.mesh = mesh
			# region_edge(up) lies in [0.965, 1.035] * region_angle.
			# Strictly outside tiles discard 100% of fragments; strictly inside tiles
			# never discard and use the zero-discard interior shader for Early-Z.
			if min_r > 1.055:
				tile_inst.visible = false
				tile_inst.material_override = _material
			elif max_r < 0.945:
				tile_inst.visible = true
				tile_inst.material_override = _interior_material
			else:
				tile_inst.visible = true
				tile_inst.material_override = _material
			used += 1
	while _tiles.size() > used:
		var tile: MeshInstance3D = _tiles.pop_back()
		tile.hide()
		tile.queue_free()
	_set_tile_cull_margin(active and _blend < 1.0)
	mesh_vertex_count = source.size()
	_built_for = key
	return true


func _indices_for(width: int, height: int) -> PackedInt32Array:
	var key := Vector2i(width, height)
	if not _tile_indices.has(key):
		var indices := PackedInt32Array()
		for row in height - 1:
			for col in width - 1:
				var a := row * width + col
				indices.append_array([a, a + width + 1, a + 1, a, a + width, a + width + 1])
		_tile_indices[key] = indices
	return _tile_indices[key]


func _set_tile_cull_margin(gliding: bool) -> void:
	for tile in _tiles:
		var margin := 0.0
		if gliding:
			var box := tile.mesh.get_aabb()
			var near := Vector3.ZERO.clamp(box.position, box.end).length()
			var far := box.position.abs().max(box.end.abs()).length()
			# The vertex shader exaggerates relief during the glide from orbit.
			margin = maxf(absf(near - 1.0), absf(far - 1.0)) * (Globe.EXAGGERATION / EXAGGERATION - 1.0)
		tile.extra_cull_margin = margin


# A new or loaded planet: the patch, and any grown one still being built,
# belong to the planet before.
func forget() -> void:
	_generation += 1
	# The old planet's kinds stay unbound until the new planet's are installed.
	GroundKind.forget()
	_ground_serial = GroundKind.serial
	_ground_version = -1
	_ground_bound = false
	_apply_globe_ground()
	_rebuild_wanted = false
	_built_for = ""
	for tile in _tiles:
		tile.hide()
		tile.queue_free()
	_tiles.clear()
	mesh_vertex_count = 0
	side = 0
	main.sim.set_region_patch(Vector3.UP, 0.0, 0)


func _exit_tree() -> void:
	GroundKind.forget()  # waits for its worker
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


# A grown patch built on the worker thread: swap it in.
func _poll_task() -> void:
	if _task < 0 or not WorkerThreadPool.is_task_completed(_task):
		return
	WorkerThreadPool.wait_for_task_completion(_task)
	_task = -1
	var arrays := _task_arrays
	_task_arrays = []
	if _task_generation != _generation:
		return  # built for the planet before a new or loaded one
	if arrays.size() == Mesh.ARRAY_MAX and _install(arrays, _task_key, _task_side):
		radius_km = _task_radius
		side = _task_side
		main.sim.set_region_patch(center, radius_km, side)
		if active:
			main.globe.set_region(center, angle(), true, 0.0)
		main.society_view.replace()  # things stand on the new mesh
	if _rebuild_wanted:
		# A request that came while the worker was busy (a second paused
		# stroke): build for the state as it is now.
		_rebuild_wanted = false
		build(main.state)


# The ground kinds (GroundKind) for Part 2's land, computed on a worker when
# the land changes and bound to the globe's and the patch's terrain materials.
func _sync_ground() -> void:
	GroundKind.poll()
	if GroundKind.serial != _ground_serial and GroundKind.texture() != null:
		_ground_serial = GroundKind.serial
		main.globe._set_surface("data_ground", GroundKind.texture())
		_ground_bound = true
		_apply_globe_ground()
	# Only snapshots of the planet main asked for: after a load the old planet's snapshot, or a late
	# publish of it, must not be classified for the new one (main gates its own syncs the same way).
	if int(main.state.get("planet_serial", 0)) != main._planet_wanted:
		return
	var version: int = int(main.state.get("version", -1))
	if version != _ground_version and main.state.get("locked", false):
		# Asked again next frame when it could not start yet.
		_ground_version = version if GroundKind.request(main.sim, main.state) else -1


func angle() -> float:
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	return radius_km / planet_km


# Into the close-up view; `glide` comes down from the orbit camera.
func enter(glide := true) -> void:
	if not build(main.state):
		return
	active = true
	_terrain.show()
	target = center
	heading = 0.0
	tilt = deg_to_rad(36.0)
	dist = 0.075
	_target_dist = dist
	main.globe.set_region(center, angle(), true, 0.0)
	# The homeland is shown in dramatic late-morning grazing light from the
	# south-west so mountain ridges and river valleys cast crisp soft shadows.
	var f := frame_at(center)
	main.sun_hold = ((f[0] as Vector3) * 0.48 - (f[1] as Vector3) * 0.36 - (f[2] as Vector3) * 0.80).normalized()
	if glide:
		_blend_from = main.rig.camera.global_transform
		_blend = 0.0
	else:
		_blend = 1.0
		main.globe.set_exaggeration(EXAGGERATION)
		main.globe.set_near(1.0)
		main.society_view.replace()  # at the close-up exaggeration now, paused or not
	_set_tile_cull_margin(glide)
	main.society_view.apply_quality()
	camera.current = true
	_apply()


func leave() -> void:
	active = false
	_terrain.hide()
	main.globe.set_exaggeration(Globe.EXAGGERATION)
	main.globe.set_near(0.0)
	if not (main.film and main.film.playing):
		main.sun_hold = Vector3.ZERO
	main.globe.set_region(center, angle(), false, 1.0 if main.state.get("locked", false) else 0.0)
	main.society_view.replace()  # back at the globe's exaggeration
	main.rig.camera.current = true
	for r in _rain_nodes:
		r.emitting = false
		r.visible = false


# Up, north and east at a place (Godot frame: y is the spin axis).
static func frame_at(dir: Vector3) -> Array:
	var up := dir.normalized()
	var north := Vector3.UP - up * up.dot(Vector3.UP)
	if north.length() < 1e-5:
		north = Vector3.FORWARD
	north = north.normalized()
	var east := north.cross(up)
	return [up, north, east]


# The ground under a place as the patch draws it (the sea flat), so the
# camera's pivot sits on the land it looks at, not at the homeland's height.
# Kept while the place, the patch and the exaggeration stay the same.
func _surface_point(dir: Vector3) -> Vector3:
	var key := "%s|%s|%.1f|%d|%.3f|%s" % [str(dir), str(center), radius_km, side, main.globe.exaggeration_now, _built_for]
	if key == _pivot_key:
		return _pivot
	var pts: PackedVector3Array = main.sim.surface_points(center, radius_km, PackedVector3Array([dir.normalized()]),
		main.globe.exaggeration_now, true)
	_pivot = pts[0] if pts.size() == 1 else dir.normalized()
	_pivot_key = key
	return _pivot


func _desired() -> Transform3D:
	var f := frame_at(target)
	var up: Vector3 = f[0]
	var fwd: Vector3 = (f[1] as Vector3) * cos(heading) + (f[2] as Vector3) * sin(heading)
	var pivot := _surface_point(target)
	var pos := pivot + up * dist * sin(tilt) - fwd * dist * cos(tilt)
	return Transform3D(Basis.IDENTITY, pos).looking_at(pivot, up)


func _apply() -> void:
	var want := _desired()
	if _blend < 1.0:
		var t := smoothstep(0.0, 1.0, _blend)
		camera.global_transform = _blend_from.interpolate_with(want, t)
		main.globe.set_exaggeration(lerpf(Globe.EXAGGERATION, EXAGGERATION, t))
		main.globe.set_near(t)
	else:
		camera.global_transform = want


func _process(delta: float) -> void:
	_poll_task()
	_sync_ground()
	if not active:
		return
	if _blend < 1.0:
		_blend = minf(1.0, _blend + delta / BLEND_S)
		if _blend >= 1.0:
			_set_tile_cull_margin(false)
			main.globe.set_exaggeration(EXAGGERATION)
			main.globe.set_near(1.0)
			main.society_view.replace()
	dist = lerpf(dist, _target_dist, 1.0 - exp(-8.0 * delta))
	_apply()
	_sync_rain()


# --- Input (main.gd forwards mouse input while the view is active) -----------------

func orbit(relative: Vector2) -> void:
	heading -= relative.x * 0.005
	tilt = clampf(tilt + relative.y * 0.004, MIN_TILT, MAX_TILT)


# Moves the pivot over the ground, kept within reach of the known land.
func pan(relative: Vector2) -> void:
	var f := frame_at(target)
	var fwd: Vector3 = (f[1] as Vector3) * cos(heading) + (f[2] as Vector3) * sin(heading)
	var right: Vector3 = fwd.cross(f[0])
	var step := dist * 0.0022
	var moved: Vector3 = (target + (-right * relative.x + fwd * relative.y) * step).normalized()
	var limit := angle() * 1.4
	if moved.angle_to(center) > limit:
		moved = center.slerp(moved, limit / moved.angle_to(center)).normalized()
	target = moved


# Glides the camera's pivot to a place in the known land.
func look_at_place(dir: Vector3) -> void:
	var d := dir.normalized()
	if d.angle_to(center) > angle() * 1.4:
		d = center.slerp(d, angle() * 1.4 / d.angle_to(center)).normalized()
	target = d
	_target_dist = clampf(_target_dist, MIN_DIST, 0.05)


# Fit both ends of a pinned weather transfer above the forecast panel.
# Keep the compass steady while the player compares winds.
func frame_weather(source: Vector3, downwind: Vector3) -> void:
	var mid := source.slerp(downwind, 0.5).normalized()
	var basis := frame_at(mid)
	var forward: Vector3 = basis[1] * cos(heading) + basis[2] * sin(heading)
	var span := source.angle_to(downwind)
	look_at_place((mid - forward * span * 0.13).normalized())
	_target_dist = clampf(span * 1.25, MIN_DIST, MAX_DIST)
	tilt = deg_to_rad(42.0)


# Reserve space for the list of branches on the right.
func frame_family(mid: Vector3, radius: float) -> void:
	var basis := frame_at(mid)
	var right: Vector3 = basis[2] * cos(heading) - basis[1] * sin(heading)
	var distance := clampf(maxf(radius * 3.65, 0.009), MIN_DIST, MAX_DIST)
	look_at_place((mid + right * distance * 0.17).normalized())
	_target_dist = distance
	tilt = deg_to_rad(48.0)


func zoom(steps: float) -> void:
	_target_dist = clampf(_target_dist * pow(0.88, steps), MIN_DIST, MAX_DIST)


# The place on the globe under a screen point (unit vector), or ZERO.
func pick(screen_pos: Vector2) -> Vector3:
	var origin := camera.project_ray_origin(screen_pos)
	var dir := camera.project_ray_normal(screen_pos)
	var b := origin.dot(dir)
	var c := origin.dot(origin) - 1.0
	var disc := b * b - c
	if disc < 0.0:
		return Vector3.ZERO
	var t := -b - sqrt(disc)
	if t < 0.0:
		return Vector3.ZERO
	return (origin + dir * t).normalized()


# --- Rain you can see falling under a paid rain's clouds ---------------------------

func _sync_rain() -> void:
	# The player's rains only (the clouds of clear skies and the echoes downwind don't rain here).
	var rains: Array = []
	for e in main.state.get("society", {}).get("events", []):
		if float(e.get("rain_mm", 0.0)) > 0.0:
			rains.append(e)
	while _rain_nodes.size() < rains.size():
		_rain_nodes.append(_make_rain())
	for i in _rain_nodes.size():
		var node := _rain_nodes[i]
		var on: bool = i < rains.size() and float(rains[i].get("clouds", 0.0)) > 0.05 and not main.state.get("paused", false)
		node.visible = i < rains.size() and float(rains[i].get("clouds", 0.0)) > 0.05
		node.emitting = on
		if i < rains.size():
			# Local y is up at the rain's centre; the streaks start under the
			# cloud shell and fall to the ground.
			var dir: Vector3 = rains[i]["direction"]
			var f := frame_at(dir)
			var basis := Basis(f[2], f[0], -(f[1] as Vector3))
			node.global_transform = Transform3D(basis, dir.normalized() * (1.0 + RAIN_TOP))


const RAIN_TOP := 0.011  # globe radii above the surface where the streaks begin


func _make_rain() -> CPUParticles3D:
	var p := CPUParticles3D.new()
	p.amount = 1200
	p.lifetime = 1.0
	p.local_coords = true
	p.particle_flag_align_y = true  # each streak along its fall
	p.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var reach: float = SimCore.society_rules()["rain_radius_km"] / planet_km * 0.7
	p.emission_box_extents = Vector3(reach, 0.001, reach)
	p.direction = Vector3(0, -1, 0)
	p.spread = 3.0
	p.gravity = Vector3.ZERO
	p.initial_velocity_min = RAIN_TOP * 0.9
	p.initial_velocity_max = RAIN_TOP * 1.1
	var quad := QuadMesh.new()
	quad.size = Vector2(0.00010, 0.0035)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = Color(0.72, 0.80, 0.90, 0.26)
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	quad.material = mat
	p.mesh = quad
	p.emitting = false
	p.visible = false
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.custom_aabb = AABB(Vector3(-0.1, -0.1, -0.1), Vector3(0.2, 0.2, 0.2))
	add_child(p)
	return p
