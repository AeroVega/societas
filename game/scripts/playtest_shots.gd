# Scripted play-test captures on a paused save: framed shots, plus measured
# camera steadiness while panning and zooming close to the ground.
#   --playtest=<dir> --save=<path> [--steps=<json path>] [--hud]
# Without --steps it runs the default tour below. Each step is a dictionary:
#   {"shot": "name", "at": "largest"|"group:<id>"|"tier:<level>"|"far"|"latlon:<lat>,<lon>",
#    "dist": 0.003, "heading": 0.35, "tilt": 40}
#   {"pan": "name", "at": ..., "dist": ..., "px": [6, 0], "frames": 90}   steadiness while panning
#   {"zoom": "name", "at": ..., "from": 0.0004, "frames": 120}            steadiness while zooming in
#   {"measure": "name", "at": ..., "dist": ..., "frames": 120}             the shot, plus instance counts and the frame-time median
#   {"audit": "name", "at": ..., "dist": ..., "radius_km": 3.0}            scenery and places: bases buried in or floating over the drawn ground
# "at" also takes "biome:<id>": settled land of that biome (the biome rows of scenery_view.gd PLANTS).
# Steadiness: a fixed ground point is projected each frame. Its screen motion
# should be smooth, so the RMS of its second difference (px) measures shake.
extends "res://scripts/world_close_shots.gd"

const DEFAULT_STEPS := [
	{"shot": "orbit", "at": "largest", "dist": 1.2, "heading": 0.0},
	{"shot": "continent", "at": "largest", "dist": 0.12, "heading": 0.0},
	{"shot": "region", "at": "largest", "dist": 0.03, "heading": 0.35, "tilt": 53},
	{"shot": "valley", "at": "largest", "dist": 0.006, "heading": 0.35, "tilt": 50},
	{"shot": "close", "at": "largest", "dist": 0.002, "heading": 0.35, "tilt": 45},
	{"shot": "fields", "at": "largest", "dist": 0.00024, "heading": 0.35, "tilt": 39},
	{"shot": "street", "at": "largest", "dist": 0.00003, "heading": 0.35, "tilt": 30},
	{"shot": "village_close", "at": "tier:2", "dist": 0.0006, "heading": 0.8, "tilt": 40},
	{"shot": "wild_close", "at": "wild", "dist": 0.0004, "heading": 0.8, "tilt": 30},
	{"shot": "far_colony_region", "at": "far", "dist": 0.03, "heading": 0.2, "tilt": 53},
	{"shot": "far_colony_close", "at": "far", "dist": 0.0006, "heading": 0.2, "tilt": 40},
	{"pan": "pan_street", "at": "largest", "dist": 0.00003, "px": [5, 2], "frames": 90},
	{"zoom": "zoom_in", "at": "largest", "from": 0.0006, "frames": 150},
]

var _hud := false
var _report: Array = []


func run_playtest(scene: Node, opts: Dictionary) -> int:
	main = scene
	tree = main.get_tree()
	out_dir = opts["playtest"]
	_hud = opts.has("hud")
	DirAccess.make_dir_recursive_absolute(out_dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(WIDTH, HEIGHT)
	if main._autosave:
		main._autosave.stop()
	if not await _load_save(opts.save):
		return 1
	if not _hud:
		_hide_hud()
	var steps: Array = DEFAULT_STEPS
	if opts.has("steps"):
		var parsed = JSON.parse_string(FileAccess.get_file_as_string(opts.steps))
		if parsed is Array:
			steps = parsed
	for step: Dictionary in steps:
		if step.has("shot"):
			var at := _resolve(String(step.get("at", "largest")))
			if at == Vector3.ZERO:
				print("PLAYTEST skip ", step.shot, " (no place)")
				continue
			await _frame_and_settle(at, float(step.get("dist", 0.003)), float(step.get("heading", 0.35)), float(step.get("tilt", 45.0)))
			await _shoot(String(step.shot))
			_report.append({"shot": step.shot, "dist": main.rig.dist, "close": main.region_view.close,
				"detail": main.region_view.detail_at(at), "tiles": main.region_view._active_nodes.size()})
			print("PLAYTEST shot ", step.shot, " close ", main.region_view.close, " detail ", main.region_view.detail_at(at))
		elif step.has("measure") or step.has("audit"):
			var label := String(step.get("measure", step.get("audit", "")))
			var spot := _resolve(String(step.get("at", "largest")))
			if spot == Vector3.ZERO:
				print("PLAYTEST skip ", label, " (no place)")
				continue
			await _frame_and_settle(spot, float(step.get("dist", 0.003)), float(step.get("heading", 0.35)), float(step.get("tilt", 45.0)))
			if step.has("measure"):
				await _shoot(label)
				await _measure(label, int(step.get("frames", 120)))
			else:
				_audit(label, float(step.get("radius_km", 3.0)))
		elif step.has("pan"):
			await _steadiness(String(step.pan), step, false)
		elif step.has("zoom"):
			await _steadiness(String(step.zoom), step, true)
	var f := FileAccess.open(out_dir.path_join("report.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(_report, "  "))
	f.close()
	return 0


# Where a step looks: a settlement by rank or id, the largest, the settlement
# farthest from the homeland, untouched land near home, or a latitude and longitude.
func _resolve(at: String) -> Vector3:
	var groups: Array = main.sim.get_groups()
	if groups.is_empty():
		return Vector3.ZERO
	var biggest: Dictionary = groups[0]
	for g in groups:
		if g.population > biggest.population:
			biggest = g
	if at == "largest":
		return main.society_view.village_site(biggest)
	if at.begins_with("group:"):
		var g: Dictionary = main.sim.get_group(int(at.get_slice(":", 1)))
		return Vector3.ZERO if g.is_empty() else main.society_view.village_site(g)
	if at.begins_with("tier:"):
		var want := int(at.get_slice(":", 1))
		for g in groups:
			if int(g.get("level", 0)) == want and int(g.get("way", 1)) == 1:
				return main.society_view.village_site(g)
		return Vector3.ZERO
	if at == "far":
		var home: Vector3 = (main.state.get("species", {}).get("direction", biggest.direction) as Vector3).normalized()
		var best: Dictionary = biggest
		for g in groups:
			if (g.direction as Vector3).angle_to(home) > (best.direction as Vector3).angle_to(home):
				best = g
		print("PLAYTEST far ", best.get("place", ""), " ", rad_to_deg((best.direction as Vector3).angle_to(home)), " deg from home")
		return main.society_view.village_site(best)
	if at == "wild":
		# Known land near the largest settlement with nobody living in the cell.
		var c: Vector3 = biggest.direction
		var f := RegionView.frame_at(c)
		for r in [0.004, 0.006, 0.009, 0.013]:
			for k in 12:
				var a := TAU * k / 12.0
				var d: Vector3 = (c + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * r).normalized()
				var info: Dictionary = main.sim.cell_info(main.sim.cell_at(d))
				if bool(info.get("land", false)) and main.region_view.detail_at(d) > 0.9:
					return d
		return c
	if at.begins_with("biome:"):
		return _find_biome(int(at.get_slice(":", 1)), groups, biggest)
	if at.begins_with("latlon:"):
		var ll := at.get_slice(":", 1).split(",")
		return load("res://scripts/automation.gd").lat_lon_dir(float(ll[0]), float(ll[1]))
	return Vector3.ZERO


func _steadiness(label: String, step: Dictionary, zooming: bool) -> void:
	var at := _resolve(String(step.get("at", "largest")))
	if at == Vector3.ZERO:
		return
	var rig: CameraRig = main.rig
	var start_dist := float(step.get("from", step.get("dist", 0.00003)))
	await _frame_and_settle(at, start_dist, 0.35, 35.0)
	var anchor: Vector3 = rig.surface_at(rig.target)
	var px: Array = step.get("px", [5, 2])
	var frames := int(step.get("frames", 90))
	var points := PackedVector2Array()
	var cams := PackedVector3Array()
	for i in frames:
		if zooming:
			rig.zoom(0.06)
		else:
			rig.pan(Vector2(float(px[0]), float(px[1])))
		await tree.process_frame
		points.append(rig.camera.unproject_position(anchor))
		cams.append(rig.camera.global_position)
		if i == frames / 2:
			await _shoot(label)
	var sum := 0.0
	var worst := 0.0
	for i in range(2, points.size()):
		var j: float = (points[i] - 2.0 * points[i - 1] + points[i - 2]).length()
		sum += j * j
		worst = maxf(worst, j)
	var rms := sqrt(sum / maxf(points.size() - 2, 1))
	_report.append({"steadiness": label, "rms_px": rms, "worst_px": worst, "end_dist": rig.dist})
	print("PLAYTEST steadiness ", label, " rms %.3f px worst %.3f px end dist %.7f" % [rms, worst, rig.dist])


# Settled land (a village's own cell, or land near one) in biome `want`: the nearest to the largest settlement.
func _find_biome(want: int, groups: Array, biggest: Dictionary) -> Vector3:
	var home: Vector3 = biggest.direction
	var order: Array = groups.duplicate()
	order.sort_custom(func(a, b): return (a.direction as Vector3).angle_to(home) < (b.direction as Vector3).angle_to(home))
	for g in order.slice(0, 400):
		var c: Vector3 = g.direction
		var f := RegionView.frame_at(c)
		for r in [0.0, 0.002, 0.004, 0.007]:
			for k in (1 if r == 0.0 else 8):
				var a := TAU * k / 8.0
				var d: Vector3 = (c + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * r).normalized()
				var info: Dictionary = main.sim.cell_info(main.sim.cell_at(d))
				if bool(info.get("land", false)) and int(info.get("biome", -1)) == want and main.region_view.detail_at(d) > 0.9:
					print("PLAYTEST biome ", want, " at ", rad_to_deg((d).angle_to(home)), " deg from the largest settlement")
					return d
	return Vector3.ZERO


# Instances drawn and the frame-time median/p95 at the current view (paused world: the cost of the draw).
func _measure(label: String, frames: int) -> void:
	var sv = main.society_view
	var counts := {"trees": 0, "rocks": 0, "cover": 0}
	var all_mmi: Dictionary = sv.scenery._mmi.duplicate()
	for key in (sv.scenery._fmmi if "_fmmi" in sv.scenery else {}):
		all_mmi["fine/" + String(key)] = sv.scenery._fmmi[key]
	for key in all_mmi:
		var mmi: MultiMeshInstance3D = all_mmi[key]
		if not mmi.visible:
			continue
		if String(key).begins_with("fine/"):
			key = String(key).trim_prefix("fine/")
		var cls := SceneryView.class_of(String(key).get_slice("/", 0))
		var name: String = "trees" if cls == SceneryView.CLASS_TREE else ("cover" if cls == SceneryView.CLASS_COVER else "rocks")
		counts[name] += mmi.multimesh.instance_count
	var fine_bands := {}
	for key in (sv.scenery._fmmi if "_fmmi" in sv.scenery else {}):
		var fm: MultiMeshInstance3D = sv.scenery._fmmi[key]
		if fm.visible:
			var cls_name: String = ["trees", "rocks", "cover", "banks"][SceneryView.class_of(String(key).get_slice("/", 0))]
			var bk := "%s %s" % [cls_name, String(key).get_file()]
			fine_bands[bk] = int(fine_bands.get(bk, 0)) + fm.multimesh.instance_count
	print("PLAYTEST fine buffers ", fine_bands)
	if "_ftiles" in sv.scenery:
		print("PLAYTEST fine tiles held ", sv.scenery._ftiles.size(), " assigned ", sv.scenery._fassign.size(), " wanted ", sv.scenery._fwanted.size(),
			" instances ", sv.scenery.fine_instances)
	var times := PackedFloat64Array()
	var last := Time.get_ticks_usec()
	for i in frames + 20:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		if i >= 20:
			times.append(float(now - last) / 1000.0)
		last = now
	times.sort()
	var med := times[times.size() / 2]
	var p95 := times[int(times.size() * 0.95)]
	_report.append({"measure": label, "scenery_instances": counts, "places_instances": sv.places.instances_drawn,
		"median_ms": med, "p95_ms": p95})
	print("PLAYTEST measure ", label, " trees ", counts.trees, " rocks ", counts.rocks, " cover ", counts.cover,
		" places ", sv.places.instances_drawn, " median %.2f ms p95 %.2f ms" % [med, p95])


# Where each placed instance's base stands against the ground as drawn (SimCore.surface_points on the
# same active tiles and exaggeration). For every instance within `radius_km` of the camera target, the
# base plane (the model's lowest point) is sampled on a 3 x 5 grid; a footprint
# point is `buried` by how far the ground is above it, `floating` when all of them are above the ground.
# The intended seat of a tree or stone is 0.3 m below its origin, so 0.5 m is the threshold printed.
func _audit(label: String, radius_km: float) -> void:
	var sv = main.society_view
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var exag: float = main.globe.exaggeration_now
	var m_per_unit := planet_km * 1000.0
	var centre: Vector3 = main.rig.surface_at(main.rig.target).normalized()
	var reach := radius_km / planet_km
	var groups := {}
	var nodes: Array = []
	for key in sv.scenery._mmi:
		if String(key).ends_with("/CARD"):
			continue
		nodes.append(["scenery", String(key), sv.scenery._mmi[key]])
	for key in (sv.scenery._fmmi if "_fmmi" in sv.scenery else {}):
		if String(key).ends_with("/CARD"):
			continue
		nodes.append(["scenery", String(key), sv.scenery._fmmi[key]])
	for key in sv.places._mmi:
		nodes.append(["places", String(key), sv.places._mmi[key]])
	for n: MultiMeshInstance3D in sv.town_activity._actor_nodes:
		nodes.append(["activity", String(n.name), n])
	for entry in nodes:
		var mmi: MultiMeshInstance3D = entry[2]
		var mm := mmi.multimesh
		if mm == null or mm.mesh == null or mm.instance_count == 0:
			continue
		var buf := mm.buffer
		var box := mm.mesh.get_aabb()
		# Places are judged at the model's lowest point over a 3 x 5 grid (a foundation is meant to be in the
		# ground). Scenery is seated by its origin: judged there, less the sink its placement gives it on purpose.
		var scenery: bool = entry[0] == "scenery"
		var y0 := 0.0 if scenery else box.position.y
		var pts := PackedVector3Array()
		var owners := PackedInt32Array()
		var xs := [0.0] if scenery else [box.position.x, box.get_center().x, box.end.x]
		var zs := [0.0] if scenery else [box.position.z, box.position.z + box.size.z * 0.25, box.get_center().z, box.position.z + box.size.z * 0.75, box.end.z]
		var allow := PackedFloat32Array()
		for i in mm.instance_count:
			var xf := AssetClearance.transform_at(buf, i * 16)
			if xf.origin.normalized().distance_to(centre) > reach:
				continue
			for x in xs:
				for z in zs:
					pts.append(xf * Vector3(x, y0, z))
					owners.append(i)
			if scenery:
				var sink := 0.08 if SceneryView.class_of(String(entry[1]).get_slice("/", 0)) == SceneryView.CLASS_COVER else 0.3
				allow.append(sink * xf.basis.x.length() * m_per_unit)
		if pts.is_empty():
			continue
		var dirs := PackedVector3Array()
		dirs.resize(pts.size())
		for k in pts.size():
			dirs[k] = pts[k].normalized()
		var ground: PackedVector3Array = main.sim.surface_points(Vector3.UP, 0.0, dirs, exag, true)
		var fam := String(entry[1]).get_slice("/", 0)
		var gname: String = "%s %s" % [entry[0], ("trees" if fam.begins_with("tree_") else fam) if entry[0] == "scenery" else fam]
		if entry[0] == "scenery":
			var cls := SceneryView.class_of(fam)
			gname = "scenery " + ["trees", "rocks", "cover", "bank stones"][cls]
		var g: Dictionary = groups.get(gname, {"n": 0, "buried05": 0, "buried2": 0, "float05": 0, "worst": 0.0, "worst_key": ""})
		var per := xs.size() * zs.size()
		var i0 := 0
		while i0 < pts.size():
			var deepest := -INF
			var shallowest := INF
			for k in range(i0, i0 + per):
				var d := (ground[k].length() - pts[k].length()) * m_per_unit
				if scenery:
					d -= allow[i0 / per]
				deepest = maxf(deepest, d)
				shallowest = minf(shallowest, d)
			g.n += 1
			if deepest > 0.5:
				g.buried05 += 1
			if deepest > 2.0:
				g.buried2 += 1
			if shallowest < -0.5:
				g.float05 += 1
			if deepest > g.worst:
				g.worst = deepest
				g.worst_key = String(entry[1])
			i0 += per
		groups[gname] = g
	var names := groups.keys()
	names.sort()
	var total := {"n": 0, "buried05": 0, "buried2": 0, "float05": 0}
	for gname in names:
		var g: Dictionary = groups[gname]
		print("PLAYTEST audit %s | %s: n %d buried>0.5m %d buried>2m %d floating>0.5m %d worst %.1f m (%s)" % [
			label, gname, g.n, g.buried05, g.buried2, g.float05, g.worst, g.worst_key])
		for k in total:
			total[k] += g[k]
	print("PLAYTEST audit %s | ALL within %.1f km: n %d buried>0.5m %d buried>2m %d floating>0.5m %d" % [
		label, radius_km, total.n, total.buried05, total.buried2, total.float05])
	_report.append({"audit": label, "radius_km": radius_km, "groups": groups, "total": total})
