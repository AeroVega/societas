# Sprint 13 captures (--visual-shots=<dir> --save=<path> --stage=<name> [--tag=<before|after>]):
# the visual overhaul's matched views. Opens a walkthrough save paused and
# takes the same views every time, so a before (Sprint 12's build) and an
# after compare at the same viewport, camera and state. Files are named
# <tag>_<stage>_<view>.png.
#   --stage=open      year 418 of the trade walkthrough: distant, regional
#                     and close-up views of the homeland, the biggest
#                     village close up, the busiest harbour and its sea
#                     crossing (boats), the mountains, a forest and a coast
#   --stage=storms    year 420, the crossing closed by storms: the same harbour
#                     and crossing views
#   --stage=remembers year 620 of the world-remembers walkthrough: the first
#                     old village site, close up and regional
#   --stage=dense     year 510 of the peoples-in-motion walkthrough: the
#                     biggest village and the homeland, the busiest scene
#   --stage=opening   the opening band's site, close and regional
#   --stage=motion-<name>  a clip of fixed-step frames (time paused; the view's
#                     clocks advance 1/24 s a frame, so a run gives the same
#                     frames at any frame rate): busy (the open crossing),
#                     closed (the same crossing in the storms), living (the
#                     busiest harbour village), abandoned (an old village site)
# Shares sprint 10's helpers (loading, looking, shooting).
extends "res://scripts/land_shots.gd"

const CLIP_FRAMES := 288        # 12 s at 24 frames a second
const CLIP_STEP := 1.0 / 24.0
const STILL_W := 1600           # stills and clip frames are scaled down to keep the captures small
const CLIP_W := 1280

var tag := "after"


func run_visual(main_node: Node, out_dir: String, save_path: String, stage: String, tag_name: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	tag = tag_name
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	Game.settings.reduce_motion = false
	if stage.begins_with("motion-"):
		await _motion(stage.trim_prefix("motion-"))
	else:
		await _stills(stage)
	print("visual shots done, year %d" % _year())


func _name(stage: String, view_name: String) -> String:
	return "%s_%s_%s" % [tag, stage, view_name]


func _group(id: int) -> Dictionary:
	for g in main.state["society"]["groups"]:
		if int(g["id"]) == id:
			return g
	return {}


func _biggest() -> Dictionary:
	var best: Dictionary = {}
	for g in main.state["society"]["groups"]:
		if best.is_empty() or float(g["population"]) > float(best["population"]):
			best = g
	return best


# The busiest pair of villages that trade by sea (open or lately closed), and its sea midpoint.
func _crossing() -> Dictionary:
	var pairs: Dictionary = main.sim.get_trade_view(float(main.state["era_years"]), TradeView.SHOWN_CLOSED_YEARS)["pairs"]
	var best: Dictionary = {}
	var best_total := -1.0
	for k in pairs:
		var p: Dictionary = pairs[k]
		if not p["sea"]:
			continue
		var total := 0.0
		for r in p["routes"]:
			total += float(r.get("total", 0.0))
		if total > best_total:
			best_total = total
			best = p
	return best


func _sea_point(p: Dictionary) -> Vector3:
	var path: PackedVector3Array = p["path"]
	var wet: PackedByteArray = p["wet"]
	var first := -1
	var last := -1
	for i in mini(path.size(), wet.size()):
		if wet[i] == 1:
			if first < 0:
				first = i
			last = i
	if first < 0:
		return path[path.size() / 2]
	return path[(first + last) / 2]


# The crossing's first landfall: the last dry point of its way before the water
# (where Sprint 13 puts a harbour).
func _landfall(p: Dictionary) -> Vector3:
	var path: PackedVector3Array = p["path"]
	var wet: PackedByteArray = p["wet"]
	for i in mini(path.size(), wet.size()):
		if wet[i] == 1:
			return path[maxi(i - 1, 0)]
	return path[0]


# Landscape spots near the homeland, found from the land itself: the highest
# ground, a forest away from the villages, and a coast.
func _spots() -> Dictionary:
	var home: Vector3 = main.region_view.center
	var dirs := PackedVector3Array()
	for ring in [60.0, 120.0, 180.0, 240.0]:
		for a in 24:
			dirs.append(offset(home, a * 15.0, ring))
	var ms: Dictionary = main.sim.map_samples(dirs)
	var h: PackedFloat32Array = ms["height_m"]
	var cells: PackedInt32Array = ms["cells"]
	var biomes: PackedByteArray = main.sim.get_texture_b()
	var high := 0
	var forest := -1
	var coast := -1
	for i in dirs.size():
		if h[i] > h[high]:
			high = i
		var b := -1 if cells[i] < 0 or cells[i] * 8 + 2 > biomes.size() else int(round(biomes.decode_half(cells[i] * 8)))
		if forest < 0 and b in [4, 8, 9, 13, 14] and h[i] > 50.0:
			forest = i
		if coast < 0 and i > 0 and (h[i] > 5.0) != (h[i - 1] > 5.0) and i % 24 != 0:
			coast = i
	return {"mountains": dirs[high], "forest": dirs[forest] if forest >= 0 else offset(home, 90.0, 120.0),
		"coast": dirs[coast] if coast >= 0 else offset(home, 225.0, 190.0)}


func _still(stage: String, view_name: String, target: Vector3, dist: float, heading: float, tilt: float) -> void:
	await look(target, dist, heading, tilt)
	quiet()
	main.ui.visible = false
	await _still_shot(_name(stage, view_name))
	main.ui.visible = true


func _still_shot(file: String) -> void:
	for i in 24:
		await tree.process_frame
	await RenderingServer.frame_post_draw
	var path := dir.path_join(file + ".png")
	_scaled(STILL_W).save_png(path)
	print("saved ", path)


# The viewport's image scaled to a width (even sizes, for the video encoder).
func _scaled(w: int) -> Image:
	var img: Image = main.get_viewport().get_texture().get_image()
	var h := int(round(float(img.get_height()) * w / img.get_width())) / 2 * 2
	img.resize(w, h, Image.INTERPOLATE_LANCZOS)
	return img


func _stills(stage: String) -> void:
	var home: Vector3 = main.region_view.center
	var so: Dictionary = main.state["society"]
	print("visual shots: %s, year %d, %d villages, %d people" % [stage, _year(), so["groups"].size(), int(so["population"])])
	if stage == "open" or stage == "storms":
		var p := _crossing()
		var sea := offset(home, 225.0, 190.0)
		var hv := sea
		if not p.is_empty():
			sea = _sea_point(p)
			hv = _landfall(p)
			var open := false
			for r in p["routes"]:
				open = open or r.get("open", false)
			print("  the crossing: %s <-> %s, open %s" % [_group(int(p["a"])).get("place", "?"), _group(int(p["b"])).get("place", "?"), str(open)])
		await _still(stage, "harbour_close", hv, 0.012, 200.0, 38.0)
		if "places" in main.society_view:
			print("  harbours: ", main.society_view.places.harbours)
		await _still(stage, "harbour_mid", hv, 0.03, 200.0, 45.0)
		await _still(stage, "crossing_regional", sea, 0.07, 225.0, 48.0)
		await _still(stage, "crossing_close", sea, 0.02, 225.0, 40.0)
		if stage == "storms":
			return
		var big := _biggest()
		var spots := _spots()
		await _still(stage, "home_regional", home, 0.12, 0.0, 55.0)
		await _still(stage, "home_close", home, 0.035, 0.0, 50.0)
		await _still(stage, "village_close", SocietyView.village_direction(big), 0.012, 30.0, 36.0)
		await _still(stage, "village_low", SocietyView.village_direction(big), 0.008, 120.0, 22.0)
		await _still(stage, "mountains_close", spots["mountains"], 0.03, 315.0, 30.0)
		await _still(stage, "forest_close", spots["forest"], 0.018, 60.0, 34.0)
		await _still(stage, "coast_close", spots["coast"], 0.022, 200.0, 36.0)
		# Distant: the planet view over the homeland.
		main.toggle_region_view()
		await tree.create_timer(2.5).timeout
		main.rig.set_view(atan2(home.x, home.z), asin(home.y), 1.9)
		await tree.create_timer(2.0).timeout
		main.ui.visible = false
		await _still_shot(_name(stage, "distant"))
		main.ui.visible = true
	elif stage == "remembers":
		var site: Dictionary = {}
		for m in so.get("marks", []):
			if int(m["kind"]) == 2:
				site = m
				break
		if site.is_empty():
			print("  no old village site")
			return
		var at: Vector3 = site["direction"]
		await _still(stage, "oldsite_close", at, 0.012, 0.0, 40.0)
		await _still(stage, "oldsite_low", at, 0.008, 90.0, 24.0)
		await _still(stage, "oldsite_regional", at, 0.06, 0.0, 50.0)
		# The village that left it, for the living-and-left pair.
		var g := _group(int(site.get("group", -1)))
		if not g.is_empty():
			await _still(stage, "movedvillage_close", SocietyView.village_direction(g), 0.012, 0.0, 40.0)
	elif stage == "ruins":
		# Ruins That Remain: a still of each distinct kind of ruin (a quick look; the full captures are ruin_shots.gd's).
		var seen := {}
		var n := 0
		var t_wait := Time.get_ticks_msec()
		await look(home, 0.012, 0.0, 40.0)
		var places = main.society_view.places
		while (not places._jobs.is_empty() or places._slots.is_empty()) and Time.get_ticks_msec() - t_wait < 120000:
			await tree.process_frame
		print("  layout drained in %d ms, %d slots" % [Time.get_ticks_msec() - t_wait, places._slots.size()])
		var ordered: Array = so.get("marks", []).duplicate()
		ordered.sort_custom(func(a, b): return int(a["stage"]) < int(b["stage"]))
		for m in ordered:
			var sig := "%d_%d_%d_%d_%d" % [int(m["cause"]), int(m["stage"]), int(m["material"]), int(int(m["works"]) != 0), int(m["later_years"] >= 0.0)]
			print("  ruin: cause %d kind %d stage %d.%.2f material %d works %d works_stage %d homes %d later %.0f burned %s - %s" % [int(m["cause"]),
				int(m["kind"]), int(m["stage"]), float(m["stage_t"]), int(m["material"]), int(m["works"]), int(m["works_stage"]),
				int(m["homes"]), float(m["later_years"]), str(m["burned"]), String(m["left"])])
			if seen.has(sig) or n >= 6:
				continue
			seen[sig] = true
			n += 1
			print("  PICK ruin%d: cause %d kind %d stage %d.%.2f material %d burned %s works %d homes %d" % [n, int(m["cause"]), int(m["kind"]),
				int(m["stage"]), float(m["stage_t"]), int(m["material"]), str(m["burned"]), int(m["works"]), int(m["homes"])])
			var site: Vector3 = main.society_view.places.ruin_sites.get(PlacesView.ruin_key(m), m["direction"])
			await _still(stage, "ruin%d_close" % n, site, 0.0035, 0.0, 35.0)
			await _still(stage, "ruin%d_low" % n, site, 0.0028, 30.0, 26.0)
			await _still(stage, "ruin%d_regional" % n, site, 0.12, 0.0, 55.0)
		print("  %d marks" % so.get("marks", []).size())
	elif stage == "dense":
		var big := _biggest()
		print("  biggest village: %s, %d people, level %d" % [big.get("place", "?"), int(big["population"]), int(big.get("level", -1))])
		await _still(stage, "village_close", SocietyView.village_direction(big), 0.012, 30.0, 36.0)
		await _still(stage, "village_mid", SocietyView.village_direction(big), 0.03, 30.0, 45.0)
		await _still(stage, "home_regional", home, 0.12, 0.0, 55.0)
	elif stage == "opening":
		var group: Dictionary = _group(0)
		if group.is_empty():
			group = _biggest()
		var at: Vector3 = main.society_view.village_site(group)
		print("  opening: home %d, hearth %s, provision %d" %
			[int(group.get("home", 0)), group.get("hearth", false), int(group.get("provision", 0))])
		await _still(stage, "camp_close", at, RegionView.MIN_DIST, 35.0, 38.0)
		await _still(stage, "camp_regional", at, 0.023, 35.0, 46.0)


# A fixed-step clip: time stays paused (the state does not change); the
# view's clocks (the planet's view time, the boats' phase) step 1/24 s a frame.
func _motion(name: String) -> void:
	var home: Vector3 = main.region_view.center
	var at := home
	var dist := 0.012
	var heading := 200.0
	var tilt := 38.0
	if name in ["busy", "closed"]:
		var p := _crossing()
		if not p.is_empty():
			at = _sea_point(p)
		dist = 0.022
		heading = 225.0
		tilt = 40.0
	elif name == "living":
		at = SocietyView.village_direction(_biggest())
	elif name == "abandoned":
		for m in main.state["society"].get("marks", []):
			if int(m["kind"]) == 2:
				at = m["direction"]
				break
		heading = 0.0
		tilt = 40.0
	await look(at, dist, heading, tilt)
	quiet()
	main.ui.visible = false
	var clip := dir.path_join(_name("motion", name))
	DirAccess.make_dir_recursive_absolute(clip)
	var trade = main.society_view.trade
	var flow0: float = main.flow_time
	for i in CLIP_FRAMES:
		main.flow_time = flow0 + i * CLIP_STEP
		if "drive" in trade:
			trade.drive = CLIP_STEP * 0.035
		await tree.process_frame
		await RenderingServer.frame_post_draw
		_scaled(CLIP_W).save_png(clip.path_join("%04d.png" % i))
	if "drive" in trade:
		trade.drive = -1.0
	main.ui.visible = true
	print("clip %s: %d frames at %s" % [name, CLIP_FRAMES, clip])
