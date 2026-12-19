# A Richer Landscape captures (--richer-shots=<dir> --save=<path> [--views=<json>] [--stage=shots|survey|orbit] [--graphics=0|1|2]):
# opens a save paused, hides the interface and every label, then shoots each
# view of a views file at the window's size, once the scenery has streamed in.
# The same views against two builds give the before and after galleries.
#   --stage=shots   (default) writes <dir>/<place>_<view>.png for every view
#   --stage=orbit   records --group=<id> or the largest settlement at minimum range (30 fps JPEG sequence)
#   --stage=survey  writes <dir>/survey.csv (the fields on a regular grid over
#                   the known land) and <dir>/groups.json, for choosing views
#
# The views file is {"places": {name: {"dir": [x, y, z], "heading": deg,
# "views": {name: {"dist": d, "tilt": deg, "heading_add": deg}}}}}; "dir" is
# the Godot-frame unit vector (lat/lon in the file are for the reader). Run
# from a real window (--resolution 1920x1080): the headless viewport is 64 px.
extends RefCounted

const GRID_KM := 8.0
const WIDTH := 1920
const HEIGHT := 1080
const IDLE_PROPS := {
	"places": ["_due", "_layout_due", "_jobs", "_pending"],
	"scenery": ["_wanted", "_pending", "_uploads", "_rb", "_up", "_tasks"],
}

var main: Node
var tree: SceneTree
var dir := ""


func run(main_node: Node, out_dir: String, save_path: String, views_path: String, stage: String, group_id := -1) -> int:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main._autosave.stop()
	if not await _load_save(save_path):
		return 1
	_hide_everything()
	main.set_process_input(false)
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(WIDTH, HEIGHT)
	for _i in 10:
		await tree.process_frame
	if stage == "orbit":
		return await _orbit(group_id)
	if stage == "survey":
		_survey()
		return 0
	var spec = JSON.parse_string(FileAccess.get_file_as_string(views_path))
	if not spec is Dictionary or not spec.has("places"):
		printerr("landscape shots: cannot read views file ", views_path)
		return 1
	print("LANDSCAPE graphics=%s window=%s build=%s" % [
		GraphicsQuality.driver_report()["graphics_quality"], main.get_viewport().get_visible_rect().size, str(SimCore.build_info())])
	for place in spec["places"]:
		var p: Dictionary = spec["places"][place]
		var d: Array = p["dir"]
		var at := Vector3(d[0], d[1], d[2]).normalized()
		for view in p["views"]:
			var v: Dictionary = p["views"][view]
			_camera(at, float(v["dist"]), deg_to_rad(float(p.get("heading", 0.0)) + float(v.get("heading_add", 0.0))), float(v["tilt"]))
			await _settle()
			await _shoot("%s_%s" % [place, view])
	return 0


func _load_save(save: String) -> bool:
	var bytes := FileAccess.get_file_as_bytes(save)
	if bytes.is_empty():
		printerr("landscape shots: cannot read save ", save)
		return false
	main.sim.load_bytes(bytes)
	main.set_paused(true)
	main._forget_planet()
	var deadline := Time.get_ticks_msec() + 60000
	while not main.state.get("locked", false) or main.state.get("busy", true):
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("landscape shots: timed out loading ", save, " ", main.state.get("message", ""))
			return false
	main.set_paused(true)
	main.come_down(true)
	main.society_view.sync(main.state)
	while main.region_view.side <= 0 or main.society_view.river_mask.is_empty():
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("landscape shots: no region patch or river mask")
			return false
	await tree.create_timer(1.0).timeout
	print("landscape shots: loaded seed %s year %.1f" % [str(main.state.get("seed", 0)), float(main.state.get("era_years", 0.0))])
	return true


func _hide_everything() -> void:
	var view: SocietyView = main.society_view
	main.ui.hide()
	main.ui.part2.tip_frozen = true
	for v in view._voice_labels:
		(v["label"] as Node).queue_free()
	view._voice_labels.clear()
	for node in [view._overlay.get_parent(), view._routes, view._territory, view._outline, view.trade._lines, view.trade._dots,
			view._war_lines, view._land_lines, view._preview_lines, view._focus_lines]:
		if node != null:
			node.hide()


func _camera(at: Vector3, dist: float, heading: float, tilt_deg: float) -> void:
	main.rig.frame(at, dist, heading, deg_to_rad(tilt_deg))


func _idle(obj: Object, names: Array) -> bool:
	for n in names:
		var val = obj.get(n)
		if val != null and (val is Array or val is Dictionary) and not val.is_empty():
			return false
	if obj.get("_sc_on") == true:
		return false
	return obj.get("_dirty") != true


# Streams the scenery in: scans from the camera, waits for the queues to empty,
# then for two successive frames to match (a guess at "done" is not enough).
func _settle() -> void:
	var p = main.society_view.places
	var s = main.society_view.scenery
	for _i in 3:
		await tree.process_frame
	if s.has_method("_scan"):
		s._scan(main.rig.camera)
	if p.has_method("_assign_bands"):
		p._assign_bands(false)
	var deadline := Time.get_ticks_msec() + 20000
	while Time.get_ticks_msec() < deadline:
		await tree.process_frame
		if _idle(p, IDLE_PROPS["places"]) and _idle(s, IDLE_PROPS["scenery"]):
			break
	var last := await _small_frame()
	for _i in 40:
		for _j in 3:
			await tree.process_frame
		var now := await _small_frame()
		var diff := _diff(last, now)
		last = now
		if diff < 0.0015:
			return
	print("landscape shots: frame still changing at the deadline")


func _small_frame() -> Image:
	await RenderingServer.frame_post_draw
	var img: Image = main.get_viewport().get_texture().get_image()
	img.resize(240, 135, Image.INTERPOLATE_BILINEAR)
	return img


func _diff(a: Image, b: Image) -> float:
	var da := a.get_data()
	var db := b.get_data()
	var total := 0
	for i in da.size():
		total += absi(da[i] - db[i])
	return float(total) / float(da.size()) / 255.0


func _shoot(shot: String) -> void:
	await RenderingServer.frame_post_draw
	var path := dir.path_join(shot + ".png")
	var img: Image = main.get_viewport().get_texture().get_image()
	if img.get_width() != WIDTH or img.get_height() != HEIGHT:
		img.resize(WIDTH, HEIGHT, Image.INTERPOLATE_LANCZOS)
	img.save_png(path)
	print("saved ", path)


# One row a grid point: the local position in km east and north of the patch
# centre, the direction, the cell's climate, the drawn height, ground fields
# and the distance to the nearest drawn river bank (1e9 when far).
func _survey() -> void:
	var rv: RegionView = main.region_view
	var mask: RiverMask = main.society_view.river_mask
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var reach := rv.radius_km * 1.2
	var n := int(reach / GRID_KM)
	var dirs := PackedVector3Array()
	var pos: Array = []
	for j in range(-n, n + 1):
		for i in range(-n, n + 1):
			var p := Vector2(i, j) * GRID_KM
			if p.length() > reach:
				continue
			pos.append(p)
			dirs.append(mask.dir_of(p))
	var ms: Dictionary = main.sim.map_samples(dirs, true)
	var cells: PackedInt32Array = ms["cells"]
	var heights: PackedFloat32Array = ms["height_m"]
	var info := {}
	var f := FileAccess.open(dir.path_join("survey.csv"), FileAccess.WRITE)
	f.store_line("i,j,x,y,z,lat,lon,cell,biome,temp,precip,elev,height,ice,volcanic,soil,volcano_km,boundary,river")
	for k in pos.size():
		var c := cells[k]
		if not info.has(c):
			info[c] = main.sim.cell_info(c)
		var ci: Dictionary = info[c]
		var g: Dictionary = main.sim.ground_at(dirs[k])
		var p: Vector2 = pos[k]
		f.store_line("%d,%d,%.6f,%.6f,%.6f,%.3f,%.3f,%d,%d,%.1f,%.0f,%.0f,%.1f,%.2f,%.3f,%.3f,%.1f,%d,%.2f" % [
			int(p.x / GRID_KM), int(p.y / GRID_KM), dirs[k].x, dirs[k].y, dirs[k].z,
			float(ci.get("latitude_deg", 0.0)), float(ci.get("longitude_deg", 0.0)), c, int(ci.get("biome", 0)),
			float(ci.get("annual_temperature_c", 0.0)), float(ci.get("annual_precipitation_mm", 0.0)),
			float(ci.get("elevation_m", 0.0)), heights[k], float(ci.get("ice", 0.0)),
			float(g.get("volcanic", 0.0)), float(g.get("soil", 0.0)), float(g.get("volcano_km", -1.0)), int(g.get("boundary", 0)),
			minf(float(mask.clearance(p)), 99.0)])
	f.close()
	var groups := []
	for g in main.groups():
		var s: Vector3 = main.society_view.village_site(g)
		groups.append({"id": g["id"], "pop": g.get("population", 0), "home": g.get("home", 0), "way": g.get("way", 0), "dir": [s.x, s.y, s.z]})
	var gf := FileAccess.open(dir.path_join("groups.json"), FileAccess.WRITE)
	gf.store_string(JSON.stringify({"planet_km": planet_km, "radius_km": rv.radius_km, "center": [rv.center.x, rv.center.y, rv.center.z],
		"step_km": GRID_KM, "groups": groups}))
	gf.close()
	print("landscape shots: survey of %d points, %d groups" % [pos.size(), groups.size()])


func _orbit(group_id: int) -> int:
	var town := {}
	for group in main.groups():
		if group_id >= 0 and int(group.id) != group_id:
			continue
		if float(group.population) > float(town.get("population", 0)):
			town = group
	if town.is_empty():
		return 1
	main.interface_hidden = true
	var site: Vector3 = main.society_view.village_site(town)
	_camera(site, CameraRig.MIN_DIST, 0.0, 38.0)
	await _settle()
	print("Orbit at ", site, " distance ", main.rig.dist)
	const FRAMES := 600
	for i in FRAMES:
		main.rig.heading = TAU * i / FRAMES
		await tree.process_frame
		await RenderingServer.frame_post_draw
		if i % 30 == 0:
			_report_foundations(site, i)
		var frame := main.get_viewport().get_texture().get_image() as Image
		if frame.save_jpg(dir.path_join("%04d.jpg" % i), 0.97) != OK:
			return 1
	return 0


# Compare published model bases against live terrain, without forcing a refit. SimCore.ground_gaps
# measures in doubles, against the tile triangles as drawn and against the modelled ground.
func _report_foundations(site: Vector3, frame: int) -> void:
	var places: PlacesView = main.society_view.places
	var bases := 0
	var worst := 0.0
	var worst_model := 0.0
	for chunk in places._chunks:
		if chunk.road or chunk.centre.distance_to(site) > 0.00001:
			continue
		for key in chunk.items:
			if not places._model_bounds.has(key):
				continue
			var bounds: AABB = places._model_bounds[key]
			var data: PackedFloat32Array = chunk.items[key]
			var offsets := PackedInt32Array()
			var anchors := PackedVector3Array()
			for j in range(0, data.size(), 16):
				offsets.append(j)
				anchors.append(chunk.centre)  # a chunk stores its models about its centre
			var gaps: PackedFloat64Array = main.sim.ground_gaps(data, offsets, anchors,
				PackedVector3Array([Vector3(0.0, bounds.position.y, 0.0)]), main.globe.exaggeration_now)
			for j in range(0, gaps.size(), 2):
				bases += 1
				worst_model = maxf(worst_model, absf(gaps[j]))
				worst = maxf(worst, absf(gaps[j + 1] if not is_nan(gaps[j + 1]) else gaps[j]))
	print("Orbit frame %d, %d bases, max offset %.3f m (%.3f m from the modelled ground)" % [frame, bases,
		worst, worst_model])
