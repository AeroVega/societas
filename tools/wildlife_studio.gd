# Photographs the ordinary animals (game/assets/art/wildlife/*.res) with the game's own shader, one sheet each:
# from the side, from ahead and from behind in daylight, the head close to, and the side and the three-quarter
# view in plain black. tools/wildlife-studio.ps1 runs it.
# godot --path game --script <absolute path of this file> -- --out=<folder> [--only=a,b] [--lod=0] [--pose=idle:0.0] [--far=1.0] [--view=head]
extends SceneTree

const DIR := "res://assets/art/wildlife/"
const PANEL := Vector2i(800, 600)
const CLIP_ROWS := 24.0

var view: SubViewport
var stage: Node3D
var cam: Camera3D
var env: Environment
var ground: MeshInstance3D
var item: MultiMeshInstance3D
var lit: ShaderMaterial
var black: ShaderMaterial
var args := {"out": "", "only": "", "lod": "0", "pose": "idle:0.0", "far": "1.0", "view": "whole"}


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.trim_prefix("--").split("=", true, 1)
		if kv.size() == 2:
			args[kv[0]] = kv[1]
	_run()


func _run() -> void:
	RenderingServer.global_shader_parameter_set("u_world_origin", Vector3(0, 1000, 0))
	view = SubViewport.new()
	view.size = PANEL
	view.own_world_3d = true
	view.msaa_3d = Viewport.MSAA_4X
	view.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	root.add_child(view)
	_build_stage()
	DirAccess.make_dir_recursive_absolute(args.out)
	var names := []
	for file in DirAccess.get_files_at(DIR):
		var id := file.trim_suffix(".remap").get_basename()
		if id != "catalogue" and (args.only == "" or id in args.only.split(",")):
			names.append(id)
	for id in names:
		await _portrait(id)
	print("STUDIO %d sheets in %s" % [names.size(), args.out])
	quit()


func _build_stage() -> void:
	stage = Node3D.new()
	view.add_child(stage)
	env = Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.62, 0.70, 0.80)
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_white = 6.0
	env.adjustment_enabled = true
	var we := WorldEnvironment.new()
	we.environment = env
	stage.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.shadow_enabled = true
	sun.light_color = Color(1.0, 0.95, 0.87)
	sun.light_energy = 2.4
	sun.directional_shadow_max_distance = 40.0
	sun.look_at_from_position(_sun() * 10.0, Vector3.ZERO)
	stage.add_child(sun)
	cam = Camera3D.new()
	stage.add_child(cam)
	ground = MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(400, 400)
	var soil := StandardMaterial3D.new()
	soil.albedo_color = Color(0.27, 0.31, 0.17)
	soil.roughness = 1.0
	plane.material = soil
	ground.mesh = plane
	stage.add_child(ground)


func _sun() -> Vector3:
	return Vector3(0.62, 0.74, -0.42).normalized()


func _day(on: bool) -> void:
	env.background_color = Color(0.47, 0.56, 0.62) if on else Color.WHITE
	env.ambient_light_energy = 0.60 if on else 0.0
	env.tonemap_exposure = 0.92
	env.tonemap_mode = Environment.TONE_MAPPER_ACES if on else Environment.TONE_MAPPER_LINEAR
	env.adjustment_contrast = 1.09 if on else 1.0
	env.ssao_enabled = on
	env.ssao_radius = 0.10
	env.ssao_intensity = 1.35
	item.material_override = lit if on else black


func _row(info: Dictionary, pose: String) -> float:
	var p := pose.split(":")
	var clip: Array = info.clips.get(p[0], info.clips["idle"])
	return clip[0] + float(p[1]) * CLIP_ROWS if p.size() > 1 else float(clip[0])


func _pose(row: float) -> void:
	item.multimesh.set_instance_custom_data(0, Color(row, row, 0.0, 90.995))


func _portrait(id: String) -> void:
	if item != null:
		item.queue_free()
	var it: Resource = load(DIR + id + ".res")
	var info: Dictionary = it.info
	lit = ShaderMaterial.new()
	lit.shader = load("res://assets/shaders/wildlife/animal.gdshader")
	black = ShaderMaterial.new()
	var dark := Shader.new()
	var code: String = lit.shader.code.strip_edges()
	dark.code = code.substr(0, code.rfind("}")) + "\n\tALBEDO = vec3(0.0);\n\tEMISSION = vec3(0.0);\n\tSPECULAR = 0.0;\n}\n"
	black.shader = dark
	for mat: ShaderMaterial in [lit, black]:
		mat.set_shader_parameter("poses", ImageTexture.create_from_image(it.poses))
		mat.set_shader_parameter("pattern", info.pattern)
		var c: Color = info.pat_col
		mat.set_shader_parameter("pat_col", Vector3(c.r, c.g, c.b))
		mat.set_shader_parameter("pat_scale", info.pat_scale)
		mat.set_shader_parameter("cover", info.get("cover", 0))
		mat.set_shader_parameter("sun_dir", _sun())
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = it.lods[int(args.lod)]
	mm.instance_count = 1
	mm.set_instance_transform(0, Transform3D())
	item = MultiMeshInstance3D.new()
	item.multimesh = mm
	item.custom_aabb = AABB(Vector3(-20, -20, -20), Vector3(40, 40, 40))
	stage.add_child(item)
	var box: AABB = it.lods[0].get_aabb()
	var bird: bool = info.body == "bird"
	if bird:              # the spread wings are folded away on the ground
		box.position.x = -info.long * 0.4
		box.size.x = info.long * 0.8
	var fish: bool = info.body == "fish"
	var sheet := Image.create(PANEL.x * 3, PANEL.y * 2, false, Image.FORMAT_RGB8)
	var rest := _row(info, args.pose)
	var step := _row(info, "swim:0.2" if fish else "walk:0.15")
	var mid := box.get_center()
	var wide := maxf(box.size.z, box.size.y * 1.25)
	var head := Vector3(0, box.end.y - box.size.y * 0.12, box.position.z + box.size.z * 0.10)
	if info.has("head"):
		head = info.head
	var close: float = info.get("head_long", info.long * 0.35)
	ground.visible = not fish
	# What to look at, from which way, how wide a view, lit or black, which pose.
	var views := [
		[mid, Vector3(1.0, 0.10, 0.0), wide * 1.18, true, rest],
		[mid, Vector3(0.75, 0.32, -0.85), wide * 1.12, true, rest],
		[head, Vector3(0.80, 0.20, -0.75), close * (2.1 if info.has("head") else 2.6), true, rest],
		[mid, Vector3(1.0, 0.0, 0.0), wide * 1.18, false, rest],
		[mid, Vector3(0.75, 0.32, -0.85), wide * 1.12, false, rest],
		[mid, Vector3(0.80, 0.75, 0.75), wide * 1.18, true, step],
	]
	if info.clips.has("glide"):
		views[5] = [Vector3(0, box.end.y * 0.4, 0), Vector3(0.35, 1.0, 0.9), info.span * 1.0, true, _row(info, "glide:0.0")]
	if args.view == "head" and info.has("head"):      # the head alone: side, three quarters, front, outline, eye and snout
		var near := close * 1.75
		var eye: Vector3 = info.get("eye", head)
		views = [
			[head, Vector3(1.0, 0.05, 0.0), near, true, rest],
			[head, Vector3(0.80, 0.20, -0.75), near, true, rest],
			[head, Vector3(0.12, 0.10, -1.0), near, true, rest],
			[head, Vector3(1.0, 0.0, 0.0), near, false, rest],
			[eye, Vector3(1.0, 0.12, -0.35), close * 0.55, true, rest],
			[head, Vector3(0.45, 0.65, -0.70), near, true, rest],
		]
	for i in views.size():
		var v: Array = views[i]
		v[2] *= float(args.far)
		_day(v[3])
		ground.visible = v[3] and not fish and not (i == 5 and info.clips.has("glide") and args.view == "whole")
		_pose(v[4])
		cam.fov = 14.0
		var away: float = v[2] / (2.0 * tan(deg_to_rad(7.0))) / (float(PANEL.x) / PANEL.y)
		cam.near = away * 0.2
		cam.far = away * 60.0
		cam.look_at_from_position(v[0] + v[1].normalized() * away, v[0])
		for k in 2:
			await process_frame
		await RenderingServer.frame_post_draw
		var shot := view.get_texture().get_image()
		shot.convert(Image.FORMAT_RGB8)
		sheet.blit_rect(shot, Rect2i(Vector2i.ZERO, PANEL), Vector2i(i % 3 * PANEL.x, i / 3 * PANEL.y))
	sheet.save_jpg("%s/%s.jpg" % [args.out, id], 0.9)
	print("STUDIO %s  %s" % [id, str(it.lods.map(func(m: ArrayMesh) -> int: return m.surface_get_array_index_len(0) / 3))])
