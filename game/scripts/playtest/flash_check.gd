# Captures what the screen does, frame by frame, for the flash check (--flash-check=<dir> [--save=<path>]
# [--views=<json>] [--only=<prefix>] [--speeds=0,1,...] [--scenes=impact,moon,lightning] [--seconds=3] [--calm]):
#
#   for each view of the views file (the "view" lines of settlement_shots.gd) of that save, time runs at each
#   speed in turn, uncapped and with news held back, while every frame drawn is kept small;
#   each scene is a sudden light on its own: a great impact and a moon torn off a new planet, or a storm's
#   lightning over the save's first view.
#
# --calm turns Reduce flashes on. Each run of frames becomes <name>.rgb (frames of 160 x 90 pixels, 3 bytes each)
# and <name>.json (its times), which tools/flash_check.py measures. Run both with tools/flash-check.ps1.
extends RefCounted

const W := 160
const H := 90
const WINDOW := Vector2i(1280, 720)
const LEAD_S := 0.7      # a speed is on this long before its frames count

var main: Node
var tree: SceneTree
var dir := ""


func run(main_node: Node, opts: Dictionary) -> int:
	main = main_node
	tree = main.get_tree()
	dir = String(opts["flash-check"])
	DirAccess.make_dir_recursive_absolute(dir)
	main._autosave.stop()
	Game.settings.reduce_flashes = opts.has("calm")
	for key in ["developer_mode", "dev_uncapped", "dev_no_stops"]:
		Game.settings[key] = true
	Game.settings_changed.emit()
	main.get_window().mode = Window.MODE_WINDOWED
	main.get_window().size = WINDOW
	var seconds := float(opts.get("seconds", "3"))
	var scenes := String(opts.get("scenes", "")).split(",", false)
	for scene in ["impact", "moon"]:   # on the new planet, before a save takes its place
		if scene in scenes:
			await _strike(scene)
	if not opts.has("save"):
		return 0
	var loader: Node = main._automation
	if not await loader._load_still(String(opts["save"])):
		return 1
	main.name_dialog.hide()
	main.name_dialog.is_open = false
	var names: PackedStringArray = main.state.get("speed_names", PackedStringArray())
	var speeds := Array(String(opts["speeds"]).split(",", false)).map(func(s: String) -> int: return int(s)) if opts.has("speeds") else range(names.size())
	var save_name := String(opts["save"]).get_file().get_basename()
	var spec = JSON.parse_string(FileAccess.get_file_as_string(String(opts.get("views", ""))))
	var found := 0
	for v in (spec.get("shots", []) if spec is Dictionary else []):
		if not v.has("view") or String(v.get("save", save_name)) != save_name or not String(v["name"]).begins_with(String(opts.get("only", ""))):
			continue
		found += 1
		main.wonders.hidden_for_test = bool(v.get("plain", false))      # without its legendary biomes, to tell whose a flash is
		if "lightning" in scenes:
			await _show(String(v["view"]))
			main.air.hold = Vector4(1.0, 1.0, 0.0, 0.3)
			main.set_speed(2)
			main.set_paused(false)
			await _capture("lightning", "lightning", 12.0)
			main.air.hold = null
			break
		for i in speeds:
			await _show(String(v["view"]))
			main.set_speed(i)
			main.set_paused(false)
			while main.state.get("paused", false) or int(main.state.get("speed_index", -1)) != i:
				await tree.process_frame
			await tree.create_timer(LEAD_S).timeout
			await _capture("%s_%d" % [v["name"], i], names[i], seconds)
	if found == 0:
		printerr("flash check: no view of ", save_name)
		return 1
	return 0


func _show(line: String) -> void:
	main.set_paused(true)
	while not main.state.get("paused", false):
		await tree.process_frame
	ViewLine.go(main, ViewLine.parse(line))
	await main._automation._settled()
	main.get_node("UI").visible = false


# A body of the greatest size, or a moon's making, seen from where the game shows it.
func _strike(kind: String) -> void:
	main.get_node("UI").visible = false
	main.rig.set_view(0.4, 0.2, 2.6)
	await tree.create_timer(1.0).timeout
	var at: Vector3 = main.rig.target
	if kind == "moon":
		# As main.make_moon, but with the camera back where it watches from before the light: the globe's
		# pattern sweeping past during that flight would be counted too.
		main._moon_strike = at
		main._watch_moon()
		await tree.create_timer(3.0).timeout
		main.moon_view.strike(at, 0.0123, 60.0, main.sim.design_moon(0.0123, 60.0), main.sim.moon_impact.bind(at, 0.0123, 60.0))
	else:
		main.event_view.launch_impact(at, {"kind": 0, "diameter_km": 60.0}, {"severity": 4, "crater_km": 900.0}, func(): pass)
	await _capture(kind, kind, 14.0 if kind == "moon" else 9.0)
	main.event_view.cancel_comet()
	main.moon_view.cancel()


func _capture(name: String, what: String, seconds: float) -> void:
	var frames := FileAccess.open(dir.path_join(name + ".rgb"), FileAccess.WRITE)
	var times := PackedFloat64Array()
	var era := float(main.state.get("era_years", 0.0))
	var from := Time.get_ticks_usec()
	while Time.get_ticks_usec() - from < seconds * 1e6:
		await RenderingServer.frame_post_draw
		times.append((Time.get_ticks_usec() - from) / 1e6)
		var img: Image = main.get_viewport().get_texture().get_image()
		img.convert(Image.FORMAT_RGB8)
		img.resize(W, H, Image.INTERPOLATE_TRILINEAR)
		frames.store_buffer(img.get_data())
	frames.close()
	var f := FileAccess.open(dir.path_join(name + ".json"), FileAccess.WRITE)
	f.store_string(JSON.stringify({"name": name, "what": what, "width": W, "height": H, "times": times,
		"years": float(main.state.get("era_years", 0.0)) - era, "reduce_flashes": Game.settings.reduce_flashes}))
	f.close()
	print("captured %s: %d frames in %.1f s, %.2f years" % [name, times.size(), seconds, float(main.state.get("era_years", 0.0)) - era])
