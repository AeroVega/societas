# Opt-in, paused Libam comparison. Only loaded by automation.gd.
extends Node

const CELL := 86213
const VIEWS := [
	["region", 0.00163, -2.62, 17.0],
	["approach", 0.000265, -2.40, 12.0],
	["crossing", 0.000034, 1.68, 24.0],
	["town", 0.000038, -1.64, 23.0],
]
var main: Node
var tour := preload("res://scripts/world_close_shots.gd").new()
var patch := {}
var center: Vector3
var town: Vector3
var bridge := MeshInstance3D.new()
var span: Dictionary
var enabled := false
var held_pose: Variant
var lots_serial := -1
var label := Label.new()

func start(scene: Node, opts: Dictionary) -> void:
	main = scene
	main._autosave.stop()
	Game.settings.show_routes = false
	tour.main = main
	tour.tree = get_tree()
	if not await tour._load_save("res://../build/libam.societas"):
		get_tree().quit(1)
		return
	var rv: RegionView = main.region_view
	var view: Node = main.society_view
	center = main.sim.cell_center(CELL)
	main.rig.frame(center, VIEWS[0][1], VIEWS[0][2], deg_to_rad(VIEWS[0][3]))
	rv.ensure_ready_sync()
	view.sync(main.state)
	view.apply_view_settings()
	town = view.village_sites.get(6, Vector3.ZERO)
	main.sun_hold = main.land_sun
	for c in main.sim.get_river_crossings():
		if c.cell == CELL and c.kind == CrossingView.Kind.BRIDGE:
			span = view.crossings._span_of(c, view._planet_km())
			break
	var t := Time.get_ticks_msec()
	patch = main.sim.prepare_valley(CELL, town, RegionView.EXAGGERATION)
	if patch.is_empty() or span.is_empty():
		push_error("Expected a resident Libam tile and bridge")
		get_tree().quit(1)
		return
	patch.key = RegionView.tile_key(patch.face, 6, patch.tx, patch.ty)
	patch.center = center
	patch.meshes = {}
	patch.bridge_cell = CELL
	var f := RegionView.frame_at(town)
	patch.frontage = {6: Vector2((center - town).dot(f[2]), (center - town).dot(f[1])).normalized()}
	_build_bridge()
	print("VALLEY prepared ", Time.get_ticks_msec() - t, " ms, ", patch.arrays[0].size(), " vertices, ", span)
	# Preserve original edge normals, including the unmodified perimeter fans.
	var live: Array = rv._cache[patch.key].arrays
	var normals: PackedVector3Array = patch.arrays[Mesh.ARRAY_NORMAL]
	for i in rv.side * rv.side:
		if patch.arrays[Mesh.ARRAY_CUSTOM1][i * 4 + 3] == 0.0:
			normals[i] = live[Mesh.ARRAY_NORMAL][i]
	patch.arrays[Mesh.ARRAY_NORMAL] = normals
	# TriangleMesh uses absolute epsilons. Build it in metres about the
	# same floating anchor as the tile, including its actual diagonal splits.
	patch.anchor = rv._cache[patch.key].anchor
	patch.meters = view._planet_km() * 1000.0
	var faces := PackedVector3Array()
	var vertices: PackedVector3Array = patch.arrays[Mesh.ARRAY_VERTEX]
	var indices: PackedInt32Array = patch.arrays[Mesh.ARRAY_INDEX]
	faces.resize(indices.size())
	for i in indices.size():
		faces[i] = vertices[indices[i]] * patch.meters
	patch.picker = TriangleMesh.new()
	patch.picker.create_from_faces(faces)
	tour._hide_hud()
	var hud := CanvasLayer.new()
	add_child(hud)
	hud.add_child(label)
	label.position = Vector2(24, 18)
	label.add_theme_font_size_override("font_size", 19)
	label.add_theme_constant_override("outline_size", 6)
	_caption()
	_frame(0)
	if opts.has("capture-valley"):
		label.visible = false
		tour.out_dir = opts["capture-valley"]
		DirAccess.make_dir_recursive_absolute(tour.out_dir)
		if opts.has("flight"):
			var status: int = await load("res://tests/valley_flight.gd").new().run(self)
			get_tree().quit(status)
		else:
			var matched := await _capture()
			get_tree().quit(0 if matched else 1)

func _caption() -> void:
	label.text = "%s    Libam    •    F6  compare     F7  region     F8  approach     F9  bridge     F5  town" % ("B   Valley" if enabled else "A   Live")

func _input(event: InputEvent) -> void:
	if not event is InputEventKey:
		return
	# This run is a paused inspection. Navigation is still polled by Main.
	get_viewport().set_input_as_handled()
	if patch.is_empty() or not event.pressed or event.echo:
		return
	match event.keycode:
		KEY_ESCAPE: get_tree().quit()
		KEY_F10: label.visible = not label.visible
		KEY_F5: _frame(3)
		KEY_F6: _toggle()
		KEY_F7, KEY_F8, KEY_F9: _frame(event.keycode - KEY_F7)

func _frame(i: int) -> void:
	var pose: Array = VIEWS[i]
	main.rig.frame(town if i == 3 or i == 1 else center, pose[1], pose[2], deg_to_rad(pose[3]))
	main.society_view.crossings._key = ""
	main.society_view.crossings._refresh()

func _toggle() -> void:
	var rv: RegionView = main.region_view
	var view: Node = main.society_view
	view.places.clear()
	view.scenery._reap_tasks(true)
	view.scenery.clear()
	enabled = not enabled
	if enabled and not patch.has("material"):
		# Start from the current frozen season, fields and river texture window.
		var mat: ShaderMaterial = rv._interior_material.duplicate()
		mat.shader = preload("res://assets/shaders/valley.gdshader")
		mat.set_shader_parameter("valley_center", center)
		mat.set_shader_parameter("valley_across", span.across)
		mat.set_shader_parameter("valley_town", town)
		main.globe.add_surface_material(mat)
		patch.material = mat
	elif enabled:
		view.river_mask.upload_to(patch.material)
		lots_serial = -1
	rv.valley_tile = patch if enabled else {}
	main.sim.show_valley(enabled)
	# Keep the existing pivot and tilt for the comparison itself. Refresh
	# clearance as soon as the player moves, even on a straight zoom.
	held_pose = main.rig.camera.global_transform
	if rv._active_nodes.has(patch.key):
		var tile := Vector3i(patch.face, patch.tx, patch.ty)
		rv._install_surface(rv._active_nodes[patch.key], rv._cache[patch.key], rv._l6_active[tile])
	view.places.sync(main.state)
	view.refresh_settlements()
	view.trade.forget_layout()
	if view.town_activity:
		view.town_activity.forget_layout()
	view.crossings.clear()
	view.crossings._refresh()
	_caption()

func _process(_delta: float) -> void:
	if patch.is_empty():
		return
	if held_pose != null and held_pose != main.rig.camera.global_transform:
		main.rig._pivot_key = ""
		held_pose = null
	bridge.visible = enabled and main.region_view._active_nodes.has(patch.key)
	var places: PlacesView = main.society_view.places
	if enabled and lots_serial != places.layouts_serial:
		lots_serial = places.layouts_serial
		var lots := PackedVector2Array()
		for home in places._village_layouts.get(6, {}).get("homes", []):
			var v: Vector3 = (home - town) * patch.meters
			lots.append(Vector2(v.dot(span.across.cross(center)), v.dot(span.across)))
		patch.material.set_shader_parameter("lot_count", mini(24, lots.size()))
		lots.resize(24)
		patch.material.set_shader_parameter("lots", lots)

func _build_bridge() -> void:
	# Reuse the game's arch in five bays. Shift the springing down to
	# meet the piers and keep a nearly level roadway over the water.
	var across: Vector3 = span.across
	var right := center.cross(across).normalized()
	var unit: float = 0.001 / main.society_view._planet_km()
	var length_m: float = span.half_km * 2000.0 + 44.0
	var bay := length_m / 5.0
	var arch := SceneryAssets.mesh("ways/bridge/LOD0")
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var block := BoxMesh.new()
	var a: Array = arch.surface_get_arrays(0)
	var verts: PackedVector3Array = a[Mesh.ARRAY_VERTEX]
	for i in verts.size():
		var v := verts[i]
		var crown := 1.3 * cos(v.z / 14.0 * PI)
		v.y = (v.y - 1.2 - crown) * 1.5
		if v.y < -0.5:
			v.y *= 1.0 + 1.15 * smoothstep(1.0, 5.5, absf(v.z))
		verts[i] = v
	a[Mesh.ARRAY_VERTEX] = verts
	var span_mesh := ArrayMesh.new()
	span_mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a)
	for i in 5:
		var at := Vector3(0, 7.1, (i - 2) * bay)
		st.append_from(span_mesh, 0, Transform3D(Basis.from_scale(Vector3(1.8, 1, bay / 14.0)), at))
	for i in 6:
		var z := (i - 2.5) * bay
		for part in [Vector3(8.6, 7.7, 4.0), Vector3(9, 0.7, 4.6)]:
			block.size = part
			st.append_from(block, 0, Transform3D(Basis.IDENTITY, Vector3(0, 6.5 - part.y * 0.5, z)))
	bridge.mesh = st.commit()
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color("6d5949")
	stone.roughness = 0.92
	bridge.material_override = stone
	bridge.transform = Transform3D(Basis(right, center, across).scaled(Vector3.ONE * unit), main.rig.surface_at(center))
	bridge.hide()
	main.world_root.add_child(bridge)

func _capture() -> bool:
	var reference := []
	var matched := true
	for mode in ["a", "b"]:
		if mode == "b":
			_toggle()
		for i in VIEWS.size():
			_frame(i)
			await tour._settle()
			_frame(i)
			for k in 10:
				await get_tree().process_frame
			var name_tag: String = mode + "_" + VIEWS[i][0]
			var state := [main.rig.camera.global_transform, main.rig.world_origin, main.rig.camera.fov,
				main.sun_direction, main.state.tick, main.state.paused]
			if mode == "a":
				reference.append(state)
			elif state != reference[i]:
				push_error("Unmatched view " + name_tag + str([reference[i], state]))
				matched = false
			print("VALLEY ", name_tag, " ", main.rig.view_transform(), " ", main.sun_direction, " ", main.state.era_years, " ", main.society_view.crossings.report)
			await tour._shoot(name_tag)
	return matched
