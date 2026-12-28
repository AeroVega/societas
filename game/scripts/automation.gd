# Scripted runs driven by command-line user arguments (after "--"):
#   --shot=<png path>          capture one screenshot when the planet is ready, then quit
#   --overlay=<0..6>           overlay for --shot
#   --load=<save file path>    load this save first, for --shot
#   --hardship=<0..8>          choose a hardship map, for --shot
#   --view=<yaw,pitch,dist>    camera for --shot (degrees, degrees, radii)
#   --select=<lat,lon>         select a cell and open the inspector for --shot
#   --help                     show the help overlay for --shot
#   --settle=<frames>          frames to wait after the planet is ready (default 30)
#   --speed=<index>            time speed for --shot (0 = 1 hour/s ... 10 = 1 million years/s)
#   --params=<k:v,k:v>         planet parameters to set for --shot, e.g. orbit_ratio:1.02
#   --seconds=<s>              real seconds to wait before the --shot capture
#   --menu=<pause|save|load|options>  open the pause menu (and a panel) for --shot
#   --acts=<k,k,...>           acts before --shot (1 comet, 2 volcanic age)
#   --wait-stage=<n>           wait until the planet's fate reaches stage n, for --shot
#   --moon=<mass,radii> [--moon-wait=<s>]  make a moon by impact before --shot (mass in Moons)
#   --sun-side=<degrees>       turn the view this far from the sun and pause, for --shot
#   --dev                      developer mode (raw cells, full engine ranges, debug readouts) for --shot
#   --bundle=<folder>          open a bug bundle (scripts/playtest/bug_bundle.gd) at its view, paused; with --shot, only take its picture
#   --view-line=<line>         the view of a line the game copied (scripts/playtest/view_line.gd), for --shot (with --load) and --open
#   --clean                    hide the interface: nothing but the planet
#   --face-act                 turn the view to the first act (with --view's pitch and distance)
#   --hold-sun=<degrees>       hold the shown sun this far west of the view's centre, 30 degrees up
#   --frames=<count>,<seconds> also capture this many frames, this far apart, as <shot>_NN.png
#   --launch-comet             launch an icy comet at the middle of the view (its streak plays) before --shot
#   --report                   print the sky reading, the events and the mean temperature with --shot
#   --shots=<dir>              capture the documentation screenshot set, then quit
#   --pace-check=<seconds> --save=<path> [--speed=<index>] [--zoom=<globe radii>] [--home]  Part 2's simulated years a second in the running game (scripts/pace_check.gd)
#   --promise                  choose a promise when opening a save
#   --bowl                     open the first gift from the previous generation
#   --flame                    open the generation in progress when loading a save
#   --aim-rain                 pin a rain forecast at the --look-cell site when opening a save
#   --open=<save path> [--look-cell=<cell>]  load a save and hand the game to the player (paused)
#   --benchmark=<json path>    run the frame-rate benchmark, then quit
#   --tour=<steps.json> --out=<dir>  a scripted play-through of the worldbuilding tools (scripts/planet_tour.gd)
#   --settlement-shots=<dir> --save=<path> [--stage=shots|survey|water|flight] [--views=<json>]  settlement captures (scripts/settlement_shots.gd)
#   --flash-check=<dir> --save=<path> --views=<json>  capture frames at every speed for the flash check (scripts/playtest/flash_check.gd)
#   --journey-probe=<dir> --save=<path> [--towns=6] [--only=visits,streets,back,g] [--film]  flies visits and measures every frame (scripts/playtest/journey_probe.gd); add --fixed-fps 60
#   --beast-shots=<dir> --save=<path> [--kinds=a,b] [--film] [--graphics=<0..2>]  a picture of each legendary beast where it lives (scripts/legends/beast_shots.gd)
#   --flow                     run the scripted play-scene walkthrough (tests/flow_test.gd), exit 0 on pass
#   --kit=<dir>                render the template review kit (scripts/review_kit.gd), then quit
extends Node

const CaptureLog := preload("res://scripts/capture_log.gd")

var main: Node
var opts := {}
var _frames_ready := 0
var _busy := false
var _booted := false


func setup(main_node: Node, args: PackedStringArray) -> void:
	main = main_node
	for a in args:
		if a.begins_with("--") and a.contains("="):
			var kv := a.substr(2).split("=", true, 1)
			opts[kv[0]] = kv[1]
		elif a.begins_with("--"):
			opts[a.substr(2)] = "true"


func _process(_delta: float) -> void:
	if _busy:
		return
	if not _booted:
		_booted = true
		CaptureLog.mark("boot")
	var state: Dictionary = main.state
	if not state.get("has_planet", false) or state.get("busy", false):
		return
	_frames_ready += 1
	if _frames_ready < int(opts.get("settle", "30")):
		return
	_busy = true
	CaptureLog.mark("planet_ready")
	if opts.has("bundle"):
		if await _open_bundle(String(opts["bundle"])) and not opts.has("shot"):
			return  # the player looks round
	elif opts.has("shot"):
		await _single_shot()
	elif opts.has("shots"):
		await load("res://scripts/screenshot_set.gd").new().run(main, opts["shots"])
	elif opts.has("pace-check"):
		await load("res://scripts/pace_check.gd").new().run_pace(main, float(opts["pace-check"]), String(opts.get("save", "")), int(opts.get("speed", -1)), float(opts.get("zoom", -1.0)), opts.has("home"))
	elif opts.has("open"):
		await _open_save()
		return  # the player plays on
	elif opts.has("tour"):
		get_tree().quit(await load("res://scripts/planet_tour.gd").new().run(main, opts["tour"], String(opts.get("out", "user://tour"))))
		return
	elif opts.has("benchmark"):
		await load("res://scripts/benchmark.gd").new().run(main, opts["benchmark"])
	elif opts.has("kit"):
		await load("res://scripts/review_kit.gd").new().run(main, opts["kit"])
	elif opts.has("settlement-shots"):
		var code: int = await load("res://scripts/settlement_shots.gd").new().run(main, opts)
		get_tree().quit(code)
		return
	elif opts.has("beast-shots"):
		get_tree().quit(await load("res://scripts/legends/beast_shots.gd").new().run(main, opts))
		return
	elif opts.has("flash-check"):
		get_tree().quit(await load("res://scripts/playtest/flash_check.gd").new().run(main, opts))
		return
	elif opts.has("journey-probe"):
		get_tree().quit(await load("res://scripts/playtest/journey_probe.gd").new().run(main, opts))
		return
	elif opts.has("flow"):
		var flow = load("res://tests/flow_test.gd")
		if flow == null or not flow.can_instantiate():
			get_tree().quit(2)
			return
		var code: int = await flow.new().run(main)
		get_tree().quit(code)
		return
	get_tree().quit()


func _exit_tree() -> void:
	CaptureLog.mark("exit")


# Loads a save and holds it still from the first. False if it can't be read.
func _load_still(path: String) -> bool:
	var bytes := FileAccess.get_file_as_bytes(path)
	if bytes.is_empty():
		printerr("cannot read ", path)
		return false
	main.sim.load_bytes(bytes)
	main.set_paused(true)
	main._forget_planet()
	while main.state.get("busy", true) or main.state.get("planet_serial", -1) != main.sim.planet_requested() or not main.state.get("paused", false):
		if main.state.get("message", "") != "" and not main.state.get("busy", true) and not main.state.get("has_planet", false):
			printerr("cannot load ", path, ": ", main.state["message"])
			return false
		await get_tree().process_frame
	await get_tree().create_timer(1.0).timeout
	return true


# The world, settings, layers and view of a bug bundle; with --shot, its picture taken again.
func _open_bundle(dir: String) -> bool:
	if not await _load_still(dir.path_join(BugBundle.WORLD)):
		return false
	main.name_dialog.hide()
	main.name_dialog.is_open = false
	var differs := BugBundle.restore(main, dir)
	if differs != "":
		printerr("bug bundle: ", differs)
	await _settled()
	print("bug bundle opened: ", ViewLine.of(main))
	if opts.has("shot"):
		await _save_picture(String(opts["shot"]))
	return true


# Cuts to a view line, and waits for the land there to stream in.
func _go_to_line(line: String) -> void:
	var v := ViewLine.parse(line)
	if v.has("error"):
		printerr("view line: ", v["error"])
		return
	ViewLine.go(main, v)
	if ViewLine.differs(main, v) != "":
		printerr("view line: ", ViewLine.differs(main, v))
	await _settled()


func _settled() -> void:
	var shots: RefCounted = load("res://scripts/settlement_shots.gd").new()
	shots.main = main
	shots.tree = get_tree()
	await shots._settle(main.rig.target)


func _save_picture(path: String) -> void:
	CaptureLog.mark("prepare " + path.get_file())
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(path)
	print("saved ", path)
	CaptureLog.mark("save " + path.get_file())


# Sprint 8: opens a save for the player (the walkthrough's start), paused,
# close up at a cell if one is given. Saves go to the tool runs' own folder.
func _open_save() -> void:
	var path := String(opts["open"])
	if not FileAccess.file_exists(path):
		main.ui.flash("No save at %s" % path)
		return
	main.sim.load_bytes(FileAccess.get_file_as_bytes(path))
	main.set_paused(true)
	main._forget_planet()
	while main.state.get("busy", true) or main.state.get("planet_serial", -1) != main.sim.planet_requested():
		await get_tree().process_frame
	if not main.state.get("locked", false):
		main.ui.flash("This opening could not be loaded.")
		return
	main.set_paused(true)
	if opts.has("view-line"):
		await _go_to_line(String(opts["view-line"]))
		return
	if opts.has("chronicles") or opts.has("sandbox"):   # whole-game UI: a save from before the modes, played as either
		var mode: int = main.MODE_SANDBOX if opts.has("sandbox") else main.MODE_CHRONICLES
		if main.play_mode() != mode:
			main.sim.choose_mode(mode)
		while main.play_mode() != mode:
			await get_tree().process_frame
		main.name_dialog.hide()
		main.name_dialog.is_open = false
		var g: Dictionary = main.sim.get_group(int(opts.get("look-group", "-1")))
		if not g.is_empty():
			main.rig.frame(g["direction"], 0.03, main.rig.heading)
			main.ui.flash("Click %s, the town in the middle of the view." % GameShell.name_of(g))
			return
	var cell := int(opts.get("look-cell", "-1"))
	if cell >= 0:
		await get_tree().create_timer(0.5).timeout
	for kind in ["bowl", "flame", "aim-rain", "promise"]:
		if opts.has(kind) and (kind != "aim-rain" or cell >= 0):
			main.present_story(kind, cell)
			return
	if cell >= 0:
		main.show_problem(main.sim.cell_center(cell))
	main.ui.flash("The walkthrough's start: year %d. Saves from this run go to the tool runs' own folder." % (
		int(floor(float(main.state["era_years"]))) + 1))


func _single_shot() -> void:
	if opts.has("load"):
		main.sim.load_bytes(FileAccess.get_file_as_bytes(String(opts["load"])))
		main._forget_planet()
		while main.state.get("busy", true) or main._fate_seen < 0:
			await get_tree().process_frame
	if opts.has("dev"):
		for key in ["developer_mode", "dev_raw_cells", "dev_engine_ranges"]:
			Game.settings[key] = true
		main._sync_developer_mode()
		main.ui.on_settings_changed()
	main.set_overlay(int(opts.get("overlay", "0")))
	if opts.has("hardship"):
		main.ui.hardships.select(int(opts["hardship"]), true)
	if opts.has("clean"):
		main.ui.visible = false
	if opts.has("speed"):
		main.set_speed(int(opts["speed"]))
	if opts.has("params"):
		# --params=key:value,key:value  (numbers), applied as one command
		var p := {}
		for kv in String(opts["params"]).split(","):
			var pair := kv.split(":")
			p[pair[0]] = float(pair[1])
		main.set_params(p)
	if opts.has("acts"):
		# Acts before the shot: 1 a comet, 2 a volcanic age, at spread-out places.
		var i := 0
		for k in String(opts["acts"]).split(","):
			main.sim.act(int(k), act_dir(i))
			main.last_edit_ms = Time.get_ticks_msec()
			i += 1
	if opts.has("moon"):
		# --moon=<mass x Moon>,<radii>: make a moon by impact, then let the animation play out.
		var mv := String(opts["moon"]).split(",")
		main._moon_strike = Vector3(0.4, 0.3, 0.85).normalized()
		main.sim.moon_impact(main._moon_strike, float(mv[0]) * 0.0123, float(mv[1]))
		await get_tree().create_timer(float(opts.get("moon-wait", "6"))).timeout
	if opts.has("wait-stage"):
		while int(main.state.get("fate", {}).get("stage", 0)) < int(opts["wait-stage"]):
			await get_tree().process_frame
		await get_tree().create_timer(0.6).timeout
	if opts.has("view"):
		var v := String(opts["view"]).split(",")
		main.rig.set_view(deg_to_rad(float(v[0])), deg_to_rad(float(v[1])), float(v[2]))
	if opts.has("view-line"):
		main.set_paused(true)
		await _go_to_line(String(opts["view-line"]))
	if opts.has("face-act"):
		var d := act_dir(0)
		var v := String(opts.get("view", "0,12,2.6")).split(",")
		main.rig.set_view(atan2(d.x, d.z), asin(clampf(d.y, -1.0, 1.0)) + deg_to_rad(float(v[1]) - 12.0), float(v[2]))
	if opts.has("hold-sun"):
		var yaw: float = main.rig.yaw + deg_to_rad(float(opts["hold-sun"]))
		var up := deg_to_rad(30.0)
		main.sun_hold = Vector3(sin(yaw) * cos(up), sin(up), cos(yaw) * cos(up))
	if opts.has("launch-comet"):
		var at: Vector3 = main.pick(get_viewport().get_visible_rect().size * 0.5)
		main.hand.take_body(1)
		main.throw_impactor(at, main.hand.body_order(at, Vector3.ZERO))
		main.hand.take("")
	if opts.has("seconds"):
		await get_tree().create_timer(float(opts["seconds"])).timeout
	if opts.has("sun-side"):
		# Turn the view to see the sun from this many degrees off its side (90: the terminator down the middle).
		var s: Vector3 = main.sun_direction
		main.rig.set_view(atan2(s.x, s.z) + deg_to_rad(float(opts["sun-side"])), deg_to_rad(10.0), 3.6)
		main.set_paused(true)
	if opts.has("select"):
		var ll := String(opts["select"]).split(",")
		select_lat_lon(float(ll[0]), float(ll[1]))
	if opts.has("section"):
		main.ui._show_section(int(opts["section"]))  # sprint 9: Part 1's panel section
	if opts.has("help"):
		main.ui.toggle_help()
	if opts.has("menu"):
		main.pause_menu.open()
		match String(opts["menu"]):
			"save":
				main.pause_menu._show_save()
			"load":
				main.pause_menu._show_load()
			"options":
				main.pause_menu._show_options()
	for i in 20:
		await get_tree().process_frame
	await _save_picture(String(opts["shot"]))
	if opts.has("report"):
		var events: Dictionary = main.state.get("events", {})
		print("sky ", main.state.get("sky", {}))
		print("ages ", events.get("ages", []).size(), " strikes ", events.get("strikes", []).size(),
			" slowed ", events.get("slowed", false))
		print("texture E key ", main.sim.get_texture_e_key())
		print("mean temperature ", main.state.get("climate", {}).get("annual_mean_temperature_c", 0.0),
			" years ", main.state.get("time_years", 0.0))
	if opts.has("frames"):
		var fv := String(opts["frames"]).split(",")
		var base := String(opts["shot"]).trim_suffix(".png")
		for f in int(fv[0]):
			await get_tree().create_timer(float(fv[1])).timeout
			await RenderingServer.frame_post_draw
			var path := "%s_%02d.png" % [base, f + 1]
			get_viewport().get_texture().get_image().save_png(path)
			print("saved ", path)
			CaptureLog.mark("frame " + path.get_file())


# Where the i-th scripted act lands: spread out, a little north of the equator.
static func act_dir(i: int) -> Vector3:
	return Vector3(cos(i * 1.3), 0.2, sin(i * 1.3)).normalized()


# Godot direction of a latitude and longitude (degrees). The core frame has z
# north; Godot has y up, so core (x, y, z) is Godot (x, z, -y).
static func lat_lon_dir(lat_deg: float, lon_deg: float) -> Vector3:
	var la := deg_to_rad(lat_deg)
	var lo := deg_to_rad(lon_deg)
	return Vector3(cos(la) * cos(lo), sin(la), -cos(la) * sin(lo))


func select_lat_lon(lat_deg: float, lon_deg: float) -> void:
	main.selected_cell = main.sim.cell_at(lat_lon_dir(lat_deg, lon_deg))
	main.globe.set_selected(main.selected_cell)
	main.ui.show_inspector(true)
