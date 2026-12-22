# Showcase stills (--beauty-shots=<dir> --save=<path> --views=<json> [--stage=shots|scout|cost|live] [--only=<name,name>]):
# opens a save paused, hides the interface, the labels and the map marks, and
# takes each view of a views file at 1920 x 1080. The same file against two
# builds gives matched before and after pictures. Run it with tools/beauty-shots.ps1.
#   --stage=shots  (default) writes <dir>/<name>.png for every view
#   --stage=scout  writes <dir>/places.json: every settlement (people, level, height,
#                  biome, climate, distance to a river), every river crossing and a
#                  thinned list of land cells, for choosing views
#   --stage=cost   prints each view's frame time with one part of the scene taken away at a time
#   --stage=live   holds the first view named by --only open for shader work (see _live)
#
# The views file is {"shots": [{"name": n, "dir": [x, y, z] or "group": id, "dist": globe radii,
# "heading": deg, "tilt": deg above the horizon, "sun": [bearing deg, height deg]}]}.
# A view may name its "save" (a file name without its ending); a run takes only its own save's views.
# "weather" [cover, storm, dust, mist] (0..1 each) holds the weather and "clouds" [km, km] picks the stretch of sky.
# "sun" is a compass bearing and a height at the place looked at; without it
# the view keeps the light the player sees there.
extends "res://scripts/landscape_shots.gd"


func run_beauty(main_node: Node, out_dir: String, save_path: String, views_path: String, stage: String, only: PackedStringArray) -> int:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main._autosave.stop()
	if not await _load_save(save_path):
		return 1
	if stage == "scout":
		_scout()
		return 0
	Game.settings.show_routes = false
	Game.settings.show_labels = false
	_hide_everything()
	main.society_view.apply_view_settings()
	main.society_view.glyphs.enabled = false
	main.society_view._settlements.hide()
	main.name_dialog.hide()   # an old save asks for the people's name; its window stays over the map otherwise
	for layer in main.find_children("*", "CanvasLayer", true, false):
		layer.hide()
	main.set_process_input(false)
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(WIDTH, HEIGHT)
	for _i in 10:
		await tree.process_frame
	var spec = JSON.parse_string(FileAccess.get_file_as_string(views_path))
	if not spec is Dictionary or not spec.has("shots"):
		printerr("beauty shots: cannot read views file ", views_path)
		return 1
	print("BEAUTY graphics=%s world_surface=%s window=%s build=%s" % [GraphicsQuality.driver_report()["graphics_quality"],
		Game.world_surface, main.get_viewport().get_visible_rect().size, str(SimCore.build_info())])
	for v in spec["shots"]:
		if v.has("save") and String(v["save"]) != save_path.get_file().get_basename():
			continue   # a view of another world
		if not only.is_empty() and not only.has(String(v["name"])):
			continue
		var at := _place_of(v)
		if at == Vector3.ZERO:
			printerr("beauty shots: no place for ", v["name"])
			return 1
		_light(at, v)
		_camera(at, float(v["dist"]), deg_to_rad(float(v.get("heading", 0.0))), float(v["tilt"]))
		await _settle()
		if stage == "live":
			await _live(at, String(v["name"]), views_path)
			return 0
		if stage == "cost":
			await _cost(String(v["name"]))
			continue
		await _time_frames(String(v["name"]))
		await _shoot(String(v["name"]))
	return 0


# The settled view's frame times: what the picture costs. Only comparable when one window runs (-Timing).
func _time_frames(shot: String) -> void:
	var vp := main.get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	for _i in 20:
		await tree.process_frame
	var gpu := 0.0
	var cpu := 0.0
	var from := Time.get_ticks_usec()
	const FRAMES := 60
	for _i in FRAMES:
		await tree.process_frame
		gpu += RenderingServer.viewport_get_measured_render_time_gpu(vp)
		cpu += RenderingServer.viewport_get_measured_render_time_cpu(vp)
	var ms := (Time.get_ticks_usec() - from) / 1000.0 / FRAMES
	RenderingServer.viewport_set_measure_render_time(vp, false)
	print("timing %s: frame %.2f ms (%.0f fps), GPU %.2f ms, render CPU %.2f ms" % [shot, ms, 1000.0 / ms, gpu / FRAMES, cpu / FRAMES])


# Waits for the terrain, the places and the scenery to stream in, then for two matching frames.
func _settle() -> void:
	var p = main.society_view.places
	var s = main.society_view.scenery
	main.region_view.ensure_ready_sync()
	main.society_view.sync(main.state)
	for _i in 3:
		await tree.process_frame
	s._scan(main.rig.camera)
	p._assign_bands(false)
	var from := Time.get_ticks_msec()
	var waiting := ""
	while Time.get_ticks_msec() - from < 25000:
		await tree.process_frame
		# Play spreads this work thinly over frames; a still can take a tenth of a second of it at a time.
		var slice := Time.get_ticks_msec()
		while Time.get_ticks_msec() - slice < 100 and _waiting(p, s) != "":
			p._process(0.0)
			s._process(0.0)
		waiting = _waiting(p, s)
		if waiting == "":
			break
	print("beauty shots: streamed in %.1f s" % ((Time.get_ticks_msec() - from) / 1000.0) if waiting == "" else "beauty shots: still waiting on " + waiting)
	var last := await _small_frame()
	for _i in 40:
		for _j in 3:
			await tree.process_frame
		var now := await _small_frame()
		var diff := _diff(last, now)
		last = now
		if diff < 0.0015:
			return


func _light(at: Vector3, v: Dictionary) -> void:
	main.sun_hold = _sun_of(at, v["sun"]) if v.has("sun") else Vector3.ZERO
	var w: Array = v.get("weather", [])
	main.air.hold_still(Vector4(w[0], w[1], w[2], w[3]) if w.size() == 4 else null,
		Vector2(v["clouds"][0], v["clouds"][1]) if v.has("clouds") else Vector2.ZERO)
	if v.has("dust_from"):   # the bearing the dust wall stands at
		var g := RegionView.frame_at(at)
		var there: Vector3 = (g[1] as Vector3) * cos(deg_to_rad(v["dust_from"])) + (g[2] as Vector3) * sin(deg_to_rad(v["dust_from"]))
		main.air.dust_from = Vector2(there.dot(g[2]), there.dot(at.cross(g[2])))
	var stroke: Array = v.get("lightning", [])   # bearing in degrees, km off, shape, how bright
	main.air.hold_flash = Vector4.ZERO
	if stroke.size() == 4:
		var f := RegionView.frame_at(at)
		var way: Vector3 = (f[1] as Vector3) * cos(deg_to_rad(stroke[0])) + (f[2] as Vector3) * sin(deg_to_rad(stroke[0]))
		var east: Vector3 = f[2]
		main.air.hold_flash = Vector4(way.dot(east), way.dot(at.cross(east)), 0.0, 0.0) * float(stroke[1]) + Vector4(0, 0, stroke[2], stroke[3])


# Holds one settled view open and retakes it, with the shaders read again from disk, each time the
# file <dir>/go changes. Its text is the folder for the picture; "stop" ends the run.
func _live(at: Vector3, shot: String, views_path: String) -> void:
	var go := dir.path_join("go")
	var home := dir
	var seen := ""
	print("live %s: ready" % shot)
	while true:
		var ask := FileAccess.get_file_as_string(go).strip_edges() if FileAccess.file_exists(go) else ""
		if ask == seen or ask == "":
			OS.delay_msec(150)
			await tree.process_frame
			continue
		seen = ask
		if ask == "stop":
			return
		for pass_no in 2:   # the includes first: what they change compiles once
			for f in DirAccess.get_files_at("res://assets/shaders"):
				if f.get_extension() != ("gdshaderinc" if pass_no == 0 else "gdshader"):
					continue
				var path := "res://assets/shaders/" + f
				var text := FileAccess.get_file_as_string(path)
				var res = load(path)
				if res.code != text:
					res.code = text
		for v in JSON.parse_string(FileAccess.get_file_as_string(views_path))["shots"]:
			if v["name"] == shot:
				_light(at, v)
		dir = home.path_join(ask.get_slice(" ", 0))
		DirAccess.make_dir_recursive_absolute(dir)
		for _i in 12:
			await tree.process_frame
		await _time_frames(shot)
		await _shoot(shot)
		print("live %s: shot %s" % [shot, ask])


# What each part of a view costs: its frame time with that part taken away.
func _cost(shot: String) -> void:
	var view: SocietyView = main.society_view
	var vp := main.get_viewport()
	var env: Environment = main.world_env.environment
	await _time_frames(shot + " all")
	for part in ["fine LOD0", "fine LOD1", "fine CARD", "coarse", "ground cover", "places", "terrain", "casters"]:
		var gone := []
		for mm in view.scenery.find_children("*", "MultiMeshInstance3D", true, false) + view.places.find_children("*", "MultiMeshInstance3D", true, false) + main.region_view._terrain.get_children():
			if not mm.visible:
				continue
			var n := String(mm.name)
			var fine: bool = n.begins_with("fine_")
			var hit := false
			match part:
				"fine LOD0": hit = fine and n.ends_with("LOD0")
				"fine LOD1": hit = fine and n.ends_with("LOD1")
				"fine CARD": hit = fine and n.ends_with("CARD")
				"coarse": hit = mm.get_parent() == view.scenery and not fine
				"ground cover": hit = fine and SceneryAssets.COVER_FAMILIES.has(n.trim_prefix("fine_").get_slice("_", 0))
				"places": hit = view.places.is_ancestor_of(mm)
				"terrain": hit = main.region_view._terrain.is_ancestor_of(mm)
				"casters": hit = mm is GeometryInstance3D and mm.cast_shadow != GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			if hit:
				gone.append(mm)
		var instances := 0
		var tris := 0
		for mm in gone:
			if mm is MultiMeshInstance3D and mm.multimesh and mm.multimesh.mesh:
				var count: int = mm.multimesh.visible_instance_count if mm.multimesh.visible_instance_count >= 0 else mm.multimesh.instance_count
				instances += count
				for f in mm.multimesh.mesh.get_surface_count():
					tris += count * mm.multimesh.mesh.surface_get_array_index_len(f) / 3
			if part == "casters":
				mm.set_meta("was", mm.cast_shadow)
				mm.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			else:
				mm.set_meta("was", mm.layers if mm is VisualInstance3D else 1)
				mm.layers = 0
		await _time_frames("%s without %s (%d nodes, %d instances, %.1f M triangles)" % [shot, part, gone.size(), instances, tris / 1e6])
		for mm in gone:
			if part == "casters":
				mm.cast_shadow = mm.get_meta("was")
			else:
				mm.layers = mm.get_meta("was")
	var msaa := vp.msaa_3d
	vp.msaa_3d = Viewport.MSAA_DISABLED
	await _time_frames(shot + " without MSAA")
	vp.msaa_3d = msaa


func _waiting(p: Object, s: Object) -> String:
	var out := "" if main.region_view.is_settled() or not main.region_view._terrain_vis else "terrain "
	for pair in [[p, IDLE_PROPS["places"]], [s, IDLE_PROPS["scenery"]]]:
		for n in pair[1]:
			if not pair[0].get(n).is_empty():
				out += "%s(%d) " % [n, pair[0].get(n).size()]
	return out + ("scan " if s._sc_on else "") + ("dirty " if s._dirty else "")


# Streaming and a sync bring the map's own marks back, so they go again just before the picture:
# the rings, the settlement discs and the outline of the known land.
func _shoot(shot: String) -> void:
	var view: SocietyView = main.society_view
	_hide_everything()
	for node in view.get_children():
		if node is MultiMeshInstance3D or node is MeshInstance3D:
			node.hide()
	view.glyphs.hide()
	main.globe.set_marks([])
	main.globe._set_surface("region_ring", 0.0)
	await tree.process_frame
	main.globe._set_surface("region_ring", 0.0)
	await super(shot)


func _place_of(v: Dictionary) -> Vector3:
	if v.has("group"):
		for g in main.groups():
			if int(g["id"]) == int(v["group"]):
				return main.society_view.village_site(g)
		return Vector3.ZERO
	var d: Array = v["dir"]
	return Vector3(d[0], d[1], d[2]).normalized()


func _sun_of(at: Vector3, sun: Array) -> Vector3:
	var f := RegionView.frame_at(at)
	var bearing := deg_to_rad(float(sun[0]))
	var height := deg_to_rad(float(sun[1]))
	var flat: Vector3 = (f[1] as Vector3) * cos(bearing) + (f[2] as Vector3) * sin(bearing)
	return ((f[0] as Vector3) * sin(height) + flat * cos(height)).normalized()


func _scout() -> void:
	var sites := []
	for g in main.groups():
		if float(g.get("population", 0.0)) <= 0.0:
			continue
		var s: Vector3 = main.society_view.village_site(g)
		var ci: Dictionary = main.sim.cell_info(main.sim.cell_at(s))
		var water: Array = main.sim.river_nearest(s)
		sites.append({"id": g["id"], "place": g.get("place", ""), "pop": int(g["population"]), "level": g.get("level", 0),
			"people": g.get("people", -1), "way": g.get("way", 0), "dir": [s.x, s.y, s.z], "biome": ci.get("biome", -1),
			"t": ci.get("annual_temperature_c", 0.0), "rain": ci.get("annual_precipitation_mm", 0.0),
			"elev": ci.get("elevation_m", 0.0), "river_km": water[0] if water.size() > 0 else -1.0})
	var a: PackedByteArray = main.sim.get_texture_a()
	var b: PackedByteArray = main.sim.get_texture_b()
	var sea := float(main.state.params.ocean_level_m)
	var cells := []
	for i in range(0, int(main.state.cell_count), 7):
		var h := a.decode_half(i * 8) - sea
		if h < 5.0:
			continue
		var c: Vector3 = main.sim.cell_center(i)
		cells.append([i, snappedf(c.x, 1e-5), snappedf(c.y, 1e-5), snappedf(c.z, 1e-5), int(h), roundi(b.decode_half(i * 8))])
	var crossings := []
	for c in main.sim.get_river_crossings():
		crossings.append(int(c["cell"]))
	var f := FileAccess.open(dir.path_join("places.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify({"year": main.state["era_years"], "radius_km": main.state.params.radius_km,
		"sites": sites, "cells": cells, "crossings": crossings}))
	f.close()
	print("beauty shots: %d settlements, %d land cells, %d crossings" % [sites.size(), cells.size(), crossings.size()])
