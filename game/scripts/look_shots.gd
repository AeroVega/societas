# Peoples You Can Tell Apart captures (--look-shots=<dir> --save=<path> [--stage=audit|recognition]):
# opens a save paused, hides the interface, every label and the overlays, and
# shoots each people's main town and the places where peoples meet. Views are
# chosen from the save's state, so the same save gives the same views before
# and after a change. Windowed at 1920 x 1080 (the headless viewport is 64 px).
#   --stage=audit        (default) per people (those with villages), the village with the most
#                        people at close (0.008, tilt 45), middle (0.03, 52) and regional
#                        (0.08, 62) range, territory tint off: <dir>/people<id>_<close|mid|regional>.png.
#                        One regional view of the first people with the territory tint on:
#                        <dir>/overlay_regional.png
#   --stage=recognition  up to four regional stills (0.08, 62, territory off) framed where two peoples'
#                        villages are nearest: <dir>/meet_<a>_<b>.png
# Both stages write <dir>/shots_<stage>.json: the camera of each shot, the villages within the frame's
# reach (group, people, size, distance from the view's centre) and the peoples, with the simulation's own
# grouping. Keep that file apart from the stills when they are shown to someone who must group them.
extends RefCounted

const KM_PER_RADIUS := 6371.0
const VIEWS := {"close": [0.008, 45.0], "mid": [0.03, 52.0], "regional": [0.08, 62.0]}
const MAX_MEETINGS := 4

var main: Node
var tree: SceneTree
var dir := ""
var _shared: RefCounted  # landscape_shots.gd: loading, hiding, the camera, settling, shooting
var _record: Array = []


func run(main_node: Node, out_dir: String, save_path: String, stage: String) -> int:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if stage == "":
		stage = "audit"
	_shared = load("res://scripts/landscape_shots.gd").new()
	_shared.main = main
	_shared.tree = tree
	_shared.dir = dir
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main._autosave.stop()
	if not await _shared._load_save(save_path):
		return 1
	_shared._hide_everything()
	# Old village sites (sprint 8): the bare-ground discs, footings and paths read as overlays, and are the
	# same in every build, so they are left out of the stills.
	var sv: SocietyView = main.society_view
	for node in [sv._site_ground, sv._footings, sv._site_paths]:
		node.hide()
	main.set_process_input(false)
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(_shared.WIDTH, _shared.HEIGHT)
	for _i in 10:
		await tree.process_frame
	print("LOOK stage=%s graphics=%s window=%s build=%s" % [stage,
		GraphicsQuality.driver_report()["graphics_quality"], main.get_viewport().get_visible_rect().size, str(SimCore.build_info())])
	var so: Dictionary = main.state["society"]
	var mains := _main_towns(so)
	if stage == "audit":
		var first := true
		for p in so["peoples"]:
			var id := int(p["id"])
			if not mains.has(id):
				continue
			var g: Dictionary = mains[id]
			for view in VIEWS:
				await _shot("people%d_%s" % [id, view], "audit", g["direction"], VIEWS[view][0], VIEWS[view][1], 20.0, so)
		var id0 := int(so["peoples"][0]["id"])
		if mains.has(id0):
			main.society_view._territory.show()
			await _shot("overlay_regional", "audit", mains[id0]["direction"], VIEWS["regional"][0], VIEWS["regional"][1], 20.0, so)
			main.society_view._territory.hide()
	elif stage == "recognition":
		var n := 0
		for m in _meetings(so):
			if n >= MAX_MEETINGS:
				break
			n += 1
			await _shot("meet_%d_%d" % [m["a"], m["b"]], "recognition", m["at"], clampf(m["angle"] * 2.2, 0.08, 0.14), 62.0, 20.0, so)
	else:
		printerr("look shots: unknown stage ", stage)
		return 1
	_write_sidecar(stage, so, mains)
	print("look shots done: stage %s, year %d" % [stage, int(main.state["era_years"]) + 1])
	return 0


# Each people's village with the most people (ties: the lower id), among the peoples that have villages.
func _main_towns(so: Dictionary) -> Dictionary:
	var best := {}
	for g in so["groups"]:
		var id := int(g["people"])
		if float(g["population"]) <= 0.0:
			continue
		if not best.has(id) or float(g["population"]) > float(best[id]["population"]):
			best[id] = g
	return best


# Pairs of peoples in contact, nearest villages first (the pair's closest two villages), most trade first.
func _meetings(so: Dictionary) -> Array:
	var out: Array = []
	var by_people := {}
	for g in so["groups"]:
		if float(g["population"]) > 0.0:
			if not by_people.has(int(g["people"])):
				by_people[int(g["people"])] = []
			by_people[int(g["people"])].append(g)
	var pairs := {}
	for c in so["contacts"]:
		pairs["%d_%d" % [c["a"], c["b"]]] = [int(c["a"]), int(c["b"]), float(c.get("traffic", 0.0)), c]
	# Also peoples that share a parent but have no contact entry: none; the simulation's contacts are the meetings.
	for key in pairs:
		var p: Array = pairs[key]
		if not by_people.has(p[0]) or not by_people.has(p[1]):
			continue
		var best := 10.0
		var at := Vector3.UP
		for ga in by_people[p[0]]:
			for gb in by_people[p[1]]:
				var ang: float = (ga["direction"] as Vector3).angle_to(gb["direction"])
				if ang < best:
					best = ang
					at = (ga["direction"] as Vector3).slerp(gb["direction"], 0.5)
		out.append({"a": p[0], "b": p[1], "traffic": p[2], "angle": best, "at": at, "state": int(p[3]["state"])})
	out.sort_custom(func(x, y): return float(x["traffic"]) > float(y["traffic"]) or (is_equal_approx(float(x["traffic"]), float(y["traffic"])) and float(x["angle"]) < float(y["angle"])))
	return out


func _shot(name: String, stage: String, at: Vector3, dist: float, tilt: float, heading_deg: float, so: Dictionary) -> void:
	_shared._camera(at, dist, deg_to_rad(heading_deg), tilt)
	await _shared._settle()
	await _shared._shoot(name)
	var towns: Array = []
	var peoples := {}
	for g in so["groups"]:
		if float(g["population"]) <= 0.0:
			continue
		var ang: float = (g["direction"] as Vector3).angle_to(at)
		if ang <= dist * 1.0:
			towns.append({"group": int(g["id"]), "people": int(g["people"]), "population": int(g["population"]), "km_from_centre": int(ang * KM_PER_RADIUS)})
			peoples[int(g["people"])] = true
	var ids := peoples.keys()
	ids.sort()
	_record.append({"file": name + ".png", "stage": stage, "dir": [at.x, at.y, at.z], "dist": dist, "tilt": tilt, "heading": heading_deg,
		"territory_tint": main.society_view._territory.visible, "peoples_visible": ids, "towns": towns})


func _write_sidecar(stage: String, so: Dictionary, mains: Dictionary) -> void:
	var peoples: Array = []
	for p in so["peoples"]:
		var id := int(p["id"])
		var mg: Dictionary = mains.get(id, {})
		peoples.append({"id": id, "name": p["name"], "parent": int(p["parent"]), "founded_years": p["founded_years"], "way": p["way_name"],
			"population": int(p["population"]), "groups": int(p["groups"]), "main_group": int(mg.get("id", -1))})
	var contacts: Array = []
	for c in so["contacts"]:
		contacts.append({"a": int(c["a"]), "b": int(c["b"]), "state": int(c["state"]), "current": bool(c.get("current", true)), "traffic": c.get("traffic", 0.0), "met_years": c["met_years"]})
	var groups_of := {}
	for g in so["groups"]:
		if float(g["population"]) > 0.0:
			var key := str(int(g["people"]))
			if not groups_of.has(key):
				groups_of[key] = []
			groups_of[key].append(int(g["id"]))
	var doc := {"seed": str(main.state.get("seed", 0)), "year": main.state["era_years"], "stage": stage, "window": [_shared.WIDTH, _shared.HEIGHT],
		"graphics": GraphicsQuality.driver_report()["graphics_quality"], "peoples": peoples, "contacts": contacts, "villages_by_people": groups_of, "shots": _record}
	var f := FileAccess.open(dir.path_join("shots_%s.json" % stage), FileAccess.WRITE)
	f.store_string(JSON.stringify(doc, "  "))
	f.close()
