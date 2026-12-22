# Scripted runs driven by command-line user arguments (after "--"):
#   --surface-replay=<dir> --save=<path> --crossing=<cell> --mode=play|stills|overlays|timing|clip [--world-surface]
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
#   --motion=<dir> [--reduced]  capture the interface motion as frames (scripts/motion_capture.gd), then quit
#   --acts=<k,k,...>           acts before --shot (1 comet, 2 volcanic age)
#   --wait-stage=<n>           wait until the planet's fate reaches stage n, for --shot
#   --moon=<mass,radii> [--moon-wait=<s>]  make a moon by impact before --shot (mass in Moons)
#   --sun-side=<degrees>       turn the view this far from the sun and pause, for --shot
#   --dev                      developer mode (raw cells, debug readouts) for --shot
#   --clean                    hide the interface: nothing but the planet (the sprint 4 test)
#   --face-act                 turn the view to the first act (with --view's pitch and distance)
#   --hold-sun=<degrees>       hold the shown sun this far west of the view's centre, 30 degrees up
#   --frames=<count>,<seconds> also capture this many frames, this far apart, as <shot>_NN.png
#   --launch-comet             launch an icy comet at the middle of the view (its streak plays) before --shot
#   --report                   print the sky reading, the events and the mean temperature with --shot
#   --shots=<dir>              capture the documentation screenshot set, then quit
#   --part2-shots=<dir>        commit the default planet and capture the eon film, the homeland and a rain (sprint 5)
#   --society-shots=<dir>      commit the default planet and capture a crisis building, answered and ignored (sprint 6)
#   --peoples-shots=<dir>      commit the default planet, let peoples part, meet and raid; capture them, the chronicles and a moved river (sprint 7)
#   --memory-shots=<dir> --save=<path>  load the walkthrough's save, move its river, capture the place before and after a flood its people remember (sprint 8)
#   --motion-shots=<dir> --save=<path> [--stage=<name>]  open a Part 2 save paused and capture sprint 9's views (scripts/motion_shots.gd)
#   --film-shots=<dir> --world=<earth|winter|arid|volcanic|locked>  build a contrasting world, commit it and capture its film (scripts/film_shots.gd)
#   --start-shots=<dir> --start-at=<polar|lat,lon>  the start picker and the opening on a chosen start (scripts/start_shots.gd)
#   --land-shots=<dir> --save=<path> [--stage=<name>]  open a Part 2 save paused and capture sprint 10's views (scripts/land_shots.gd)
#   --trade-shots=<dir> --save=<path> --stage=<name>  open a walkthrough save paused and capture sprint 11's views (scripts/trade_shots.gd)
#   --open=<path> --chronicles|--sandbox --look-group=<id>  open a save paused, in that mode, over a town (tools/whole-game-ui.ps1)
#   --slice-shots=<dir> --save=<path> [--stage=<name>]  the Chronicles journey through the new interface, captured and checked (scripts/slice_shots.gd)
#   --visual-shots=<dir> --save=<path> --stage=<name> [--tag=<name>]  open a walkthrough save paused and capture sprint 13's matched views and clips (scripts/visual_shots.gd)
#   --town-shots=<dir> --save=<path> --stage=<name>    living town stills, parity, slow check & clips (scripts/town_shots.gd)
#   --towns-shots=<dir> --save=<path> [--group=<id>]    a town or city close up and its footprint at regional zoom (scripts/towns_shots.gd; --group=-1 picks the highest level)
#   --zoom-shots=<dir> --save=<path> --stage=scroll|slow|edge|goto|timing [--group=<id>]  One Continuous Zoom: orbit to a village and back by the wheel (scripts/zoom_shots.gd)
#   --culture-shots=<dir> --save=<path>  open a knowledge travels save paused and capture its villages' culture, labels off (scripts/culture_shots.gd)
#   --slow-shots=<dir> --save=<path> [--earth]  Part 2 at the slow speeds: what moves, and matched frames (scripts/slow_shots.gd)
#   --pace-check=<seconds> --save=<path> [--speed=<index>] [--zoom=<globe radii>] [--home]  Part 2's simulated years a second in the running game (scripts/pace_check.gd)
#   --promise                  choose a promise when opening a save
#   --bowl                     open the first gift from the previous generation
#   --flame                    open the generation in progress when loading a save
#   --aim-rain                 pin a rain forecast at the --look-cell site when opening a save
#   --open=<save path> [--look-cell=<cell>]  load a save and hand the game to the player (paused), close up at a cell: the sprint 8 walkthrough
#   --landscape-shots=<dir> [--save=<path>] [--reference=<frames.json>] [--landscape-mode=stills|timing|clip|badges]  matched regional terrain captures
#   --far-view-shots=<dir> [--save=<path>] [--reference=<camera.json>] [--far-view-mode=measure|timing|clip|stills|reopen|all] [--graphics=0|1|2]  far-view scenery captures and timings
#   --richer-shots=<dir> --save=<path> [--views=<json>] [--stage=shots|survey|orbit] [--group=<id>] [--graphics=0|1|2]  A Richer Landscape galleries, labels off (scripts/landscape_shots.gd)
#   --beauty-shots=<dir> --save=<path> --views=<json> [--stage=shots|scout] [--only=<name,name>]  showcase stills from a views file (scripts/beauty_shots.gd, tools/beauty-shots.ps1)
#   --ruin-shots=<dir> --save=<path> [--stage=inventory|causes|ageing|resettled|regional|check]  Ruins That Remain: the ruins in a save by cause, age and layer, and the view-side check (scripts/ruin_shots.gd, tools/ruins-that-remain.ps1)
#   --look-shots=<dir> --save=<path> [--stage=audit|recognition] [--graphics=0|1|2]  Peoples You Can Tell Apart: each people's town at three zooms, and meeting places, labels off (scripts/look_shots.gd)
#   --benchmark=<json path>    run the frame-rate benchmark, then quit
#   --flow                     run the scripted play-scene walkthrough (tests/flow_test.gd), exit 0 on pass
#   --kit=<dir>                render the template review kit (scripts/review_kit.gd), then quit
extends Node

var main: Node
var opts := {}
var _frames_ready := 0
var _busy := false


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
	var state: Dictionary = main.state
	if not state.get("has_planet", false) or state.get("busy", false):
		return
	_frames_ready += 1
	if _frames_ready < int(opts.get("settle", "30")):
		return
	_busy = true
	if opts.has("shot"):
		await _single_shot()
	elif opts.has("shots"):
		await load("res://scripts/screenshot_set.gd").new().run(main, opts["shots"])
	elif opts.has("part2-shots"):
		await load("res://scripts/part2_shots.gd").new().run(main, opts["part2-shots"])
	elif opts.has("society-shots"):
		await load("res://scripts/society_shots.gd").new().run(main, opts["society-shots"])
	elif opts.has("peoples-shots"):
		await load("res://scripts/peoples_shots.gd").new().run(main, opts["peoples-shots"])
	elif opts.has("memory-shots"):
		await load("res://scripts/memory_shots.gd").new().run(main, opts["memory-shots"], String(opts.get("save", "")))
	elif opts.has("motion-shots"):
		await load("res://scripts/motion_shots.gd").new().run(main, opts["motion-shots"], String(opts.get("save", "")), String(opts.get("stage", "")))
	elif opts.has("film-shots"):
		await load("res://scripts/film_shots.gd").new().run(main, opts["film-shots"], String(opts.get("world", "earth")))
	elif opts.has("start-shots"):
		await load("res://scripts/start_shots.gd").new().run(main, opts["start-shots"])
	elif opts.has("land-shots"):
		await load("res://scripts/land_shots.gd").new().run(main, opts["land-shots"], String(opts.get("save", "")), String(opts.get("stage", "")))
	elif opts.has("trade-shots"):
		await load("res://scripts/trade_shots.gd").new().run(main, opts["trade-shots"], String(opts.get("save", "")), String(opts.get("stage", "")))
	elif opts.has("slice-shots"):
		await load("res://scripts/slice_shots.gd").new().run_slice(main, opts["slice-shots"], String(opts.get("save", "")), String(opts.get("stage", "journey")))
	elif opts.has("visual-shots"):
		await load("res://scripts/visual_shots.gd").new().run_visual(main, opts["visual-shots"], String(opts.get("save", "")), String(opts.get("stage", "")), String(opts.get("tag", "after")))
	elif opts.has("zoom-shots"):
		await load("res://scripts/zoom_shots.gd").new().run_zoom(main, opts["zoom-shots"], String(opts.get("save", "")), String(opts.get("stage", "scroll")), int(opts.get("group", -1)))
	elif opts.has("towns-shots"):
		await load("res://scripts/towns_shots.gd").new().run_towns(main, opts["towns-shots"], String(opts.get("save", "")), int(opts.get("group", -1)), float(opts.get("dist", 0.0105)), float(opts.get("tilt", 42.0)))
	elif opts.has("town-shots"):
		await load("res://scripts/town_shots.gd").new().run_town(main, opts["town-shots"], String(opts.get("save", "")), String(opts.get("stage", "open")))
	elif opts.has("culture-shots"):
		await load("res://scripts/culture_shots.gd").new().run_culture(main, opts["culture-shots"], String(opts.get("save", "")))
	elif opts.has("slow-shots"):
		await load("res://scripts/slow_shots.gd").new().run_slow(main, opts["slow-shots"], String(opts.get("save", "")), opts.has("earth"))
	elif opts.has("surface-replay"):
		var code: int = await load("res://tests/surface_replay.gd").new().replay(main, opts)
		if code >= 0:
			get_tree().quit(code)
		return
	elif opts.has("pace-check"):
		await load("res://scripts/pace_check.gd").new().run_pace(main, float(opts["pace-check"]), String(opts.get("save", "")), int(opts.get("speed", -1)), float(opts.get("zoom", -1.0)), opts.has("home"))
	elif opts.has("open"):
		await _open_save()
		return  # the player plays on
	elif opts.has("landscape-shots"):
		var code: int = await load("res://tests/landscape_capture.gd").new().run(
			main, opts["landscape-shots"], opts.get("save", ""), opts.get("reference", ""), opts.get("landscape-mode", "all"))
		get_tree().quit(code)
		return
	elif opts.has("richer-shots"):
		var richer_code: int = await load("res://scripts/landscape_shots.gd").new().run(
			main, opts["richer-shots"], String(opts.get("save", "")), String(opts.get("views", "")), String(opts.get("stage", "shots")), int(opts.get("group", -1)))
		get_tree().quit(richer_code)
		return
	elif opts.has("beauty-shots"):
		var beauty_code: int = await load("res://scripts/beauty_shots.gd").new().run_beauty(
			main, opts["beauty-shots"], String(opts.get("save", "")), String(opts.get("views", "")), String(opts.get("stage", "shots")),
			String(opts.get("only", "")).split(",", false))
		get_tree().quit(beauty_code)
		return
	elif opts.has("look-shots"):
		var look_code: int = await load("res://scripts/look_shots.gd").new().run(
			main, opts["look-shots"], String(opts.get("save", "")), String(opts.get("stage", "audit")))
		get_tree().quit(look_code)
		return
	elif opts.has("ruin-shots"):
		var ruin_code: int = await load("res://scripts/ruin_shots.gd").new().run(
			main, opts["ruin-shots"], String(opts.get("save", "")), String(opts.get("stage", "inventory")))
		get_tree().quit(ruin_code)
		return
	elif opts.has("far-view-shots"):
		var drv = load("res://tests/far_view_capture.gd")
		if drv == null or not drv.can_instantiate():
			get_tree().quit(2)
			return
		var code: int = await drv.new().run(
			main, opts["far-view-shots"], opts.get("save", ""), opts.get("reference", ""), opts.get("far-view-mode", "all"))
		get_tree().quit(code)
		return
	elif opts.has("benchmark"):
		await load("res://scripts/benchmark.gd").new().run(main, opts["benchmark"])
	elif opts.has("land-review"):
		var result: int = await load("res://scripts/land_review.gd").new().capture(main, opts)
		get_tree().quit(result)
		return
	elif opts.has("playtest"):
		var pt_code: int = await load("res://scripts/playtest_shots.gd").new().run_playtest(main, opts)
		get_tree().quit(pt_code)
		return
	elif opts.has("world-close-shots"):
		var wc_code: int = await load("res://scripts/world_close_shots.gd").new().run(
			main, opts["world-close-shots"], String(opts.get("save", "build/planetwide_seed1_y1300.societas")))
		get_tree().quit(wc_code)
		return
	elif opts.has("motion"):
		await load("res://scripts/motion_capture.gd").new().run(main, opts["motion"], opts.has("reduced"))
		get_tree().quit()
	elif opts.has("kit"):
		await load("res://scripts/review_kit.gd").new().run(main, opts["kit"])
	elif opts.has("flow"):
		var flow = load("res://tests/flow_test.gd")
		if flow == null or not flow.can_instantiate():
			get_tree().quit(2)
			return
		var code: int = await flow.new().run(main)
		get_tree().quit(code)
		return
	get_tree().quit()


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
		Game.settings.developer_mode = true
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
		main.moon_mass = float(mv[0]) * 0.0123
		main.moon_distance = float(mv[1])
		main._moon_strike = Vector3(0.4, 0.3, 0.85).normalized()
		main.sim.moon_impact(main._moon_strike, main.moon_mass, main.moon_distance)
		await get_tree().create_timer(float(opts.get("moon-wait", "6"))).timeout
	if opts.has("wait-stage"):
		while int(main.state.get("fate", {}).get("stage", 0)) < int(opts["wait-stage"]):
			await get_tree().process_frame
		await get_tree().create_timer(0.6).timeout
	if opts.has("view"):
		var v := String(opts["view"]).split(",")
		main.rig.set_view(deg_to_rad(float(v[0])), deg_to_rad(float(v[1])), float(v[2]))
	if opts.has("face-act"):
		var d := act_dir(0)
		var v := String(opts.get("view", "0,12,2.6")).split(",")
		main.rig.set_view(atan2(d.x, d.z), asin(clampf(d.y, -1.0, 1.0)) + deg_to_rad(float(v[1]) - 12.0), float(v[2]))
	if opts.has("hold-sun"):
		var yaw: float = main.rig.yaw + deg_to_rad(float(opts["hold-sun"]))
		var up := deg_to_rad(30.0)
		main.sun_hold = Vector3(sin(yaw) * cos(up), sin(up), cos(yaw) * cos(up))
	if opts.has("launch-comet"):
		main.set_act(1)
		main._do_act(get_viewport().get_visible_rect().size * 0.5)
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
	await RenderingServer.frame_post_draw
	var img := get_viewport().get_texture().get_image()
	img.save_png(String(opts["shot"]))
	print("saved ", opts["shot"])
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
