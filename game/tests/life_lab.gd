# The close views of the age of life by themselves, without a planet: each is built from settings kept in
# a file (a tour's {"life": "settings", "out": ..}) and played by hand, so that one can be looked at a few
# seconds after it was changed:
#
#   godot --path game --resolution 1280x720 res://tests/life_lab.tscn -- --settings=<file> --out=<folder>
#     --kinds=1,3 (LifePassages) --times=2,8,15 --make={"scene": .., "make": ..} (another than would be chosen;
#     models side by side: {"scene": "res://tests/life_show.gd", "make": "swimmers/Darter,swimmers/Giant"})
#     --with={"temp_c": 4} (readings changed) --clip=<from>,<to>,<fps> (every frame instead) --name=<prefix>
extends Control

var journey := {}


func _ready() -> void:
	_run.call_deferred()


func _args() -> Dictionary:
	var out := {}
	for a in OS.get_cmdline_user_args():
		out[a.trim_prefix("--").get_slice("=", 0)] = a.substr(a.find("=") + 1)
	return out


func _run() -> void:
	var args := _args()
	var out: String = args["out"]
	DirAccess.make_dir_recursive_absolute(out)
	var kinds := Array(String(args.get("kinds", "1,2,3,5,6")).split(",")).map(func(k): return int(k))
	var times := Array(String(args.get("times", "2,8,15")).split(",")).map(func(t): return float(t))
	var name: String = args.get("name", String(args["settings"]).get_file().get_basename())
	var root := get_tree().root
	GraphicsQuality.apply(root)
	var hud := Control.new()
	hud.set_anchors_preset(Control.PRESET_FULL_RECT)
	var under := ColorRect.new()               # stands for the planet: what shows of it is plain to see
	under.color = Color(1, 0, 1)
	under.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(under)
	add_child(hud)
	journey = {"hud": hud}
	var all: Array = bytes_to_var(FileAccess.get_file_as_bytes(args["settings"]))
	for pair: Array in all:
		var setting: Dictionary = pair[1]
		if not int(setting["kind"]) in kinds:
			continue
		setting.merge(JSON.parse_string(args.get("with", "{}")), true)
		var stage := LifeStage.new()
		stage.setup(self)
		var began := Time.get_ticks_usec()
		LifeCasting.forced = JSON.parse_string(args.get("make", "{}"))
		stage.put_up(setting)
		if stage.scene == null:
			continue
		stage._come_to_stand(true)
		print("lab: %s %d %s built in %d ms, %d shots" % [name, setting["kind"], stage.scene.part, (Time.get_ticks_usec() - began) / 1000, stage.scene.shots.size()])
		RenderingServer.viewport_set_measure_render_time(stage._port.get_viewport_rid(), true)
		for i in 90:
			stage.advance(0.0)
			await get_tree().process_frame
		if args.has("clip"):
			var c := String(args["clip"]).split_floats(",")
			times = range(int((c[1] - c[0]) * c[2])).map(func(i): return c[0] + i / c[2])
		var s := 0.0
		var sheet: Image = null
		for t: float in times:
			var n := maxi(int(ceil((t - s) * 30.0)), 1)
			var dt := (t - s) / n
			for i in n:
				s += dt
				RenderingServer.global_shader_parameter_set("u_planet_time", 40.0 + s)
				stage.show_at(s, INF)
				stage.advance(dt)
				if i % 12 == 0:
					await get_tree().process_frame
			await get_tree().process_frame
			await RenderingServer.frame_post_draw
			var shot := root.get_texture().get_image()
			shot.convert(Image.FORMAT_RGB8)
			shot.resize(1280, roundi(1280.0 * shot.get_height() / shot.get_width()), Image.INTERPOLATE_BILINEAR)
			if not args.has("clip"):
				# All of a scene on one page.
				var small := shot.duplicate() as Image
				small.resize(800, roundi(800.0 * shot.get_height() / shot.get_width()), Image.INTERPOLATE_LANCZOS)
				var across := 2 if times.size() <= 4 else 3
				if sheet == null:
					sheet = Image.create(800 * across, small.get_height() * ceili(times.size() / float(across)), false, Image.FORMAT_RGB8)
				var i := times.find(t)
				sheet.blit_rect(small, Rect2i(Vector2i.ZERO, small.get_size()), Vector2i(i % across * 800, i / across * small.get_height()))
			var file := "%s/%s_%d_%s.jpg" % [out, name, setting["kind"], ("%06.2f" % t) if not args.has("clip") else "%05d" % times.find(t)]
			shot.save_jpg(file, 0.92)
		if sheet != null:
			sheet.save_jpg("%s/%s_%d.jpg" % [out, name, setting["kind"]], 0.9)
		var gpu := RenderingServer.viewport_get_measured_render_time_gpu(stage._port.get_viewport_rid())
		print("lab: %s %d gpu %.2f ms, draws %d, triangles %d" % [name, setting["kind"], gpu, stage._port.get_render_info(Viewport.RENDER_INFO_TYPE_VISIBLE, Viewport.RENDER_INFO_DRAW_CALLS_IN_FRAME), stage._port.get_render_info(Viewport.RENDER_INFO_TYPE_VISIBLE, Viewport.RENDER_INFO_PRIMITIVES_IN_FRAME)])
		stage.dismiss()
		stage._port.free()
		hud.get_child(0).free()
	get_tree().quit()
