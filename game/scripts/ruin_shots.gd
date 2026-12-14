# Ruins That Remain captures (--ruin-shots=<dir> --save=<path> --stage=<name> [--graphics=0|1|2]):
# opens a save paused and shoots the ruins in it, at 1920 x 1080 in a real window (the headless
# viewport is 64 px). Views are chosen from the save's own marks, so the same save gives the same
# views. Run by tools/ruins-that-remain.ps1.
#   --stage=inventory  prints and writes <dir>/ruin_inventory.json: the marks by cause, material and
#                      land (wet or dry), their ages and layers. No images.
#   --stage=causes     the youngest ruin of each cause, close, labels off (cause_<name>.png), and with
#                      the tip the pointer would show (cause_<name>_tip.png); <dir>/ruin_tips.json
#                      holds the tip text beside the record entry it traces to
#   --stage=ageing     four real sites (daub on wet and on dry land, stone and timber on dry land: the saves hold no wet stone),
#                      shot every 100 simulated years for 400 years while the save plays on; one
#                      sheet per site, left to right and top to bottom (ageing_<site>.png)
#   --stage=resettled  a ruin with a later people's village beside it: both close, labels off
#                      (resettled.png), with the tip (resettled_tip.png)
#   --stage=regional   two regional views with ruins and living places, labels on, then labels off
#                      (regional_<n>_labels.png, regional_<n>.png)
#   --stage=check      the view-side check: every ruin the snapshot holds is laid out and can be
#                      pointed at, every laid-out ruin is a mark, and every mark has its record id
#                      and clue; again after 200 more years. Exit code 1 on a failure.
extends RefCounted

const KM_PER_RADIUS := 6371.0
const WET := 0.55       # reclaim at or above this: wet land
const DRY := 0.35       # at or below: dry land
const CENTURIES := [0, 100, 200, 300, 400]
const TILE := Vector2i(800, 450)

var main: Node
var tree: SceneTree
var dir := ""
var _shared: RefCounted   # landscape_shots.gd: loading, hiding, the camera, settling, shooting
var _notes := {}
var _failed := 0


func run(main_node: Node, out_dir: String, save_path: String, stage: String) -> int:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	_shared = load("res://scripts/landscape_shots.gd").new()
	_shared.main = main
	_shared.tree = tree
	_shared.dir = dir
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main._autosave.stop()
	if not await _shared._load_save(save_path):
		return 1
	main.set_process_input(false)
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(_shared.WIDTH, _shared.HEIGHT)
	for _i in 10:
		await tree.process_frame
	print("RUINS stage=%s graphics=%s window=%s build=%s" % [stage,
		GraphicsQuality.driver_report()["graphics_quality"], main.get_viewport().get_visible_rect().size, str(SimCore.build_info())])
	_notes = {"stage": stage, "save": save_path.get_file(), "year": Game.part2_year(float(main.state["era_years"]))}
	if stage != "regional":
		_shared._hide_everything()
	match stage:
		"inventory":
			_inventory()
		"causes":
			await _causes()
		"ageing":
			await _ageing()
		"resettled":
			await _resettled()
		"regional":
			await _regional()
		"check":
			await _check()
		_:
			printerr("ruin shots: unknown stage ", stage)
			return 1
	var f := FileAccess.open(dir.path_join("ruin_%s.json" % stage), FileAccess.WRITE)
	f.store_string(JSON.stringify(_notes, "  "))
	f.close()
	print("ruin shots done: stage %s, year %d, %d failures" % [stage, Game.part2_year(float(main.state["era_years"])), _failed])
	return 1 if _failed > 0 else 0


# --- Reading the snapshot ---------------------------------------------------------------------

func _marks() -> Array:
	var out: Array = []
	for m in main.state["society"].get("marks", []):
		if SocietyView.ruin_drawn(m):
			out.append(m)
	return out


func _key(m: Dictionary) -> String:
	return PlacesView.ruin_key(m)


func _find(key: String) -> Dictionary:
	for m in _marks():
		if _key(m) == key:
			return m
	return {}


func _land(m: Dictionary) -> String:
	var r := float(m["reclaim"])
	return "wet" if r >= WET else ("dry" if r <= DRY else "mild")


func _group_near(m: Dictionary, people := -1) -> Array:
	# [the nearest living village of a people (or any), its distance in km]
	var best: Dictionary = {}
	var best_km := 1e9
	for g in main.groups():
		if float(g["population"]) <= 0.0 or (people >= 0 and int(g["people"]) != people):
			continue
		var km: float = (g["direction"] as Vector3).angle_to(m["direction"]) * KM_PER_RADIUS
		if km < best_km:
			best_km = km
			best = g
	return [best, best_km]


func _entry(id: int) -> Dictionary:
	for e in main.sim.get_record():
		if int(e["id"]) == id:
			return e
	return {}


func _describe(m: Dictionary) -> Dictionary:
	var e := _entry(int(m["record"]))
	return {"key": _key(m), "cause": int(m["cause"]), "kind": int(m["kind"]), "material": int(m["material"]), "land": _land(m),
		"reclaim": snappedf(float(m["reclaim"]), 0.01), "stage": int(m["stage"]), "stage_t": snappedf(float(m["stage_t"]), 0.01),
		"works_stage": int(m["works_stage"]), "age_years": snappedf(float(m["age_years"]), 0.1), "works": int(m["works"]),
		"homes": int(m["homes"]), "burned": bool(m["burned"]), "people": String(m["people_name"]), "later_years": float(m["later_years"]),
		"later_people": String(m["later_people_name"]), "clue": String(m["clue"]), "record": int(m["record"]),
		"record_title": String(e.get("title", "(entry no longer held; the clue stands)")), "record_text": String(e.get("text", "")),
		"title": SocietyView.ruin_title(m), "lines": SocietyView.ruin_lines(m)}


func _inventory() -> void:
	var table := {}
	var marks := _marks()
	for m in marks:
		var k := "cause %d, %s, %s" % [int(m["cause"]), ["daub", "timber", "mudbrick", "stone"][int(m["material"])], _land(m)]
		if not table.has(k):
			table[k] = {"n": 0, "youngest_years": 1e9, "oldest_years": 0.0, "layered": 0, "stage_counts": [0, 0, 0, 0, 0]}
		var t: Dictionary = table[k]
		t["n"] += 1
		t["youngest_years"] = minf(t["youngest_years"], float(m["age_years"]))
		t["oldest_years"] = maxf(t["oldest_years"], float(m["age_years"]))
		t["layered"] += 1 if float(m["later_years"]) >= 0.0 else 0
		t["stage_counts"][int(m["stage"])] += 1
	var keys := table.keys()
	keys.sort()
	for k in keys:
		print("  %s: %s" % [k, str(table[k])])
	print("  %d marks drawn, %d in the snapshot" % [marks.size(), main.state["society"].get("marks", []).size()])
	# How many lie within the region patch around the homeland (what the benchmark's close and regional views can reach).
	var rv: RegionView = main.region_view
	var near := 0
	for m in marks:
		if (m["direction"] as Vector3).angle_to(rv.center) * KM_PER_RADIUS <= rv.radius_km:
			near += 1
	print("  %d of them within the region patch (%.0f km) around the homeland" % [near, rv.radius_km])
	_notes["in_region_patch"] = near
	_notes["region_patch_km"] = rv.radius_km
	_notes["table"] = table
	_notes["marks_drawn"] = marks.size()


# --- Shots ------------------------------------------------------------------------------------

func _view_ruin(m: Dictionary, dist: float, tilt: float, heading: float) -> Vector3:
	var places = main.society_view.places
	var at: Vector3 = places.ruin_sites.get(_key(m), m["direction"])
	_shared._camera(at, dist, deg_to_rad(heading), tilt)
	main.society_view.sync(main.state)
	await _shared._settle()
	main.society_view.sync(main.state)
	return at


func _drain_layout() -> void:
	var places = main.society_view.places
	var t0 := Time.get_ticks_msec()
	# A snapshot waiting (_due, then _layout_due) is a layout not yet begun: the slots are the last one's.
	while (not places._due.is_empty() or not places._layout_due.is_empty() or places._task >= 0 or not places._jobs.is_empty()
			or places._slots.is_empty()) and Time.get_ticks_msec() - t0 < 120000:
		await tree.process_frame


# The tip the pointer would show on a ruin, drawn by the HUD itself (the interface comes back for it).
func _tip_shot(name: String, m: Dictionary, at: Vector3) -> void:
	var view: SocietyView = main.society_view
	view._sync_old_sites(main.state)
	var screen := Vector2(-1.0, -1.0)
	for i in mini(view._site_list.size(), view._site_points.size()):
		if _key(view._site_list[i]) == _key(m):
			screen = view._screen_point(main.region_view.camera, view._site_points[i])
	if screen.x < 0.0:
		print("  no tip: ", _key(m), " is not under the camera")
		return
	main.ui.show()
	main.ui.part2.show_tip_at(screen)
	for _i in 6:
		await tree.process_frame
	await _shot(name)
	main.ui.hide()
	main.ui.part2.tip_frozen = true


func _causes() -> void:
	await _drain_layout()
	var names := ["raid", "war", "flood", "decline"]
	var tips := {}
	for cause in 4:
		var best: Dictionary = {}
		for m in _marks():
			if int(m["cause"]) == cause and int(m["stage"]) <= 2 and (best.is_empty() or float(m["age_years"]) < float(best["age_years"])):
				best = m
		if best.is_empty():
			print("  no drawn ruin of cause ", cause)
			continue
		var d := _describe(best)
		print("  %s: %s" % [names[cause], str(d)])
		tips[names[cause]] = d
		var at: Vector3 = await _view_ruin(best, 0.0035, 35.0, 20.0)
		await _shot("cause_" + names[cause])
		await _tip_shot("cause_%s_tip" % names[cause], best, at)
	# The flood on wet, green land too (its silt is pale: it should read there as well as on pale ground).
	var wet: Dictionary = {}
	for m in _marks():
		if int(m["cause"]) == 2 and _land(m) == "wet" and int(m["stage"]) <= 2 and (wet.is_empty() or float(m["age_years"]) < float(wet["age_years"])):
			wet = m
	if not wet.is_empty():
		var wd := _describe(wet)
		tips["flood_wet"] = wd
		print("  flood on wet land: ", wd)
		await _view_ruin(wet, 0.0035, 35.0, 20.0)
		await _shot("cause_flood_wet")
	_notes["causes"] = tips


# --- Ageing ------------------------------------------------------------------------------------

# Plays the save on at the top speed until the era reaches the year, then pauses.
func _advance_to(years: float, seconds := 240.0) -> bool:
	main.set_speed(main.part2_speed(30.0))
	main.set_paused(false)
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if float(main.state["era_years"]) >= years:
			main.set_paused(true)
			await tree.create_timer(0.5).timeout
			_shared._hide_everything()
			return true
		if main.state.get("paused", false):
			main.set_paused(false)
	main.set_paused(true)
	return false


# Real sites to follow: the youngest ruins of each material on wet and dry land, with no village beside them.
func _sites() -> Array:
	var wants := [["daub", 0, "wet"], ["daub", 0, "dry"], ["stone", 3, "dry"], ["timber", 1, "dry"]]
	var out: Array = []
	var used := {}
	for w in wants:
		var best: Dictionary = {}
		var note := ""
		for pass_no in 3:
			# Pass 0 the exact land and material; 1 the same material on mild land; 2 any land.
			for m in _marks():
				if int(m["material"]) != w[1] or used.has(_key(m)):
					continue
				var land := _land(m)
				if pass_no == 0 and land != w[2]:
					continue
				if pass_no == 1 and land == ("dry" if w[2] == "wet" else "wet"):
					continue
				if int(m["stage"]) > 2 or float(_group_near(m)[1]) < 30.0:
					continue
				if best.is_empty() or float(m["age_years"]) < float(best["age_years"]):
					best = m
			if not best.is_empty():
				note = "" if pass_no == 0 else ("nearest: %s land (reclaim %.2f)" % [_land(best), float(best["reclaim"])])
				break
		if best.is_empty():
			print("  no real %s ruin on %s land in this save" % [w[0], w[2]])
			continue
		used[_key(best)] = true
		out.append({"name": "%s_%s" % [w[0], w[2]], "key": _key(best), "note": note, "want": w})
	return out


func _ageing() -> void:
	await _drain_layout()
	var sites := _sites()
	var start := float(main.state["era_years"])
	var tiles := {}      # site name -> [Image or null]
	var record := {}
	for s in sites:
		tiles[s["name"]] = []
		record[s["name"]] = {"key": s["key"], "note": s["note"], "steps": []}
	for step in CENTURIES.size():
		if step > 0:
			var ok := await _advance_to(start + float(CENTURIES[step]))
			if not ok:
				print("  the clock did not reach year +", CENTURIES[step])
			await _drain_layout()
		print("  +%d years (year %d)" % [CENTURIES[step], Game.part2_year(float(main.state["era_years"]))])
		for s in sites:
			var m := _find(s["key"])
			var steps: Array = record[s["name"]]["steps"]
			if m.is_empty():
				print("    %s: nothing is left to see" % s["name"])
				steps.append({"plus_years": CENTURIES[step], "gone": true})
				tiles[s["name"]].append(null)
				continue
			var d := _describe(m)
			d["plus_years"] = CENTURIES[step]
			steps.append(d)
			print("    %s: stage %d.%02d works %d, age %.0f, %s" % [s["name"], int(m["stage"]), int(float(m["stage_t"]) * 100.0), int(m["works_stage"]), float(m["age_years"]), String(m["left"])])
			await _view_ruin(m, 0.0035, 35.0, 20.0)
			await RenderingServer.frame_post_draw
			var img: Image = main.get_viewport().get_texture().get_image()
			img.resize(TILE.x, TILE.y, Image.INTERPOLATE_LANCZOS)
			tiles[s["name"]].append(img)
	for s in sites:
		_sheet("ageing_" + String(s["name"]), tiles[s["name"]])
	_notes["sites"] = record
	_notes["start_year"] = Game.part2_year(start)


# The tiles in a grid of three across, a missing one (nothing left) left dark.
func _sheet(name: String, tiles: Array) -> void:
	var cols := 3
	var rows := int(ceil(float(tiles.size()) / cols))
	var sheet := Image.create(cols * TILE.x, rows * TILE.y, false, Image.FORMAT_RGB8)
	sheet.fill(Color(0.07, 0.07, 0.08))
	for i in tiles.size():
		if tiles[i] != null:
			var img: Image = tiles[i]
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i((i % cols) * TILE.x, (i / cols) * TILE.y))
	var path := dir.path_join(name + ".png")
	sheet.save_png(path)
	print("saved ", path)


# --- Resettlement ------------------------------------------------------------------------------

func _resettled() -> void:
	await _drain_layout()
	var best: Dictionary = {}
	var best_g: Dictionary = {}
	var best_km := 1e9
	for m in _marks():
		if float(m["later_years"]) < 0.0 or int(m["later_people"]) < 0 or int(m["stage"]) > 2:
			continue
		var near := _group_near(m, int(m["later_people"]))
		if near[0].is_empty():
			continue
		# A later people's village close to an older site: a different people, and years after the ending (not
		# the other side of a war taking the ground the same season), the nearest first.
		var gap: float = float(m["later_years"]) - float(m["years"])
		if int(m["later_people"]) == int(m["people"]) or gap < 30.0:
			continue
		var km: float = near[1]
		if km < best_km:
			best_km = km
			best = m
			best_g = near[0]
	if best.is_empty():
		print("  no ruin with a later people's village beside it")
		_failed += 1
		return
	var d := _describe(best)
	d["later_village"] = {"group": int(best_g["id"]), "people": int(best_g["people"]), "km_from_ruin": snappedf(_group_near(best, int(best["later_people"]))[1], 0.1),
		"population": int(best_g["population"])}
	print("  ", d)
	_notes["resettled"] = d
	# Framed on the footings where they stand (beside the living place, not under it) and the village.
	var at: Vector3 = main.society_view.places.ruin_sites.get(_key(best), best["direction"])
	var town: Vector3 = main.society_view.village_site(best_g)
	var mid: Vector3 = at.slerp(town, 0.5)
	var span: float = at.angle_to(town)
	_shared._camera(mid, clampf(span * 1.7 + 0.003, 0.005, 0.02), deg_to_rad(20.0), 38.0)
	main.society_view.sync(main.state)
	await _shared._settle()
	main.society_view.sync(main.state)
	await _shot("resettled")
	await _tip_shot("resettled_tip", best, at)


# --- Regional views ----------------------------------------------------------------------------

func _regional() -> void:
	await _drain_layout()
	# Two centres: where the most ruins lie within a regional view among living villages, and a flood site's.
	var centres: Array = []
	var marks := _marks()
	var best_n := -1
	var best_at := Vector3.ZERO
	for m in marks:
		var n := 0
		for o in marks:
			if (o["direction"] as Vector3).angle_to(m["direction"]) < 0.05:
				n += 1
		var g_n := 0
		for g in main.groups():
			if (g["direction"] as Vector3).angle_to(m["direction"]) < 0.05:
				g_n += 1
		if g_n >= 2 and n > best_n:
			best_n = n
			best_at = m["direction"]
	centres.append({"at": best_at, "n": best_n, "what": "the most ruins among living villages"})
	var flood: Dictionary = {}
	for m in marks:
		if int(m["cause"]) == 2 and (best_at as Vector3).angle_to(m["direction"]) > 0.15 and (flood.is_empty() or float(m["age_years"]) < float(flood["age_years"])):
			flood = m
	if not flood.is_empty():
		centres.append({"at": flood["direction"], "n": 1, "what": "a flood's old site and its neighbours"})
	_notes["centres"] = centres
	var n_shot := 0
	for c in centres:
		n_shot += 1
		_shared._camera(c["at"], 0.12, deg_to_rad(15.0), 55.0)
		main.society_view.sync(main.state)
		await _shared._settle()
		main.ui.show()
		main.ui.part2.tip_frozen = false
		await tree.create_timer(0.8).timeout
		await _shot("regional_%d_labels" % n_shot)
	_shared._hide_everything()
	n_shot = 0
	for c in centres:
		n_shot += 1
		_shared._camera(c["at"], 0.12, deg_to_rad(15.0), 55.0)
		main.society_view.sync(main.state)
		await _shared._settle()
		await _shot("regional_%d" % n_shot)
	# One nearer view of the first centre: the middle zoom.
	_shared._camera(centres[0]["at"], 0.04, deg_to_rad(15.0), 50.0)
	main.society_view.sync(main.state)
	await _shared._settle()
	await _shot("middle_1")


# --- The check ---------------------------------------------------------------------------------

func _check_once(label: String) -> void:
	var places = main.society_view.places
	var view: SocietyView = main.society_view
	await _drain_layout()
	var so: Dictionary = main.state["society"]
	var marks: Array = so.get("marks", [])
	var drawn := _marks()
	var held := {}
	for e in main.sim.get_record():
		held[int(e["id"])] = true
	var problems: Array = []
	var no_entry := 0
	# 1. Every mark has the record entry that tells its ending, or at least the id and the clue.
	for m in marks:
		if int(m["record"]) < 0:
			problems.append("mark %s has no record id" % _key(m))
		elif not held.has(int(m["record"])):
			no_entry += 1   # the record has dropped the entry; the clue and the id stand
		if String(m["clue"]) == "" or String(m["left"]) == "":
			problems.append("mark %s has no clue or no account of what is left" % _key(m))
	# 2. Every drawn ruin is laid out (a slot, a site), and every laid-out ruin is a mark.
	var slots := {}
	for slot in places._slots:
		if (slot as String).begins_with("ruin_"):
			slots[slot] = true
	var want_slots := {}
	var seen := {}
	for m in marks:
		var base := "ruin_%d_%d_%d" % [int(m["cell"]), int(float(m["years"])), int(m["kind"])]
		var slot := base
		var n := 1
		while seen.has(slot):
			n += 1
			slot = "%s_%d" % [base, n]
		seen[slot] = true
		want_slots[slot] = true
	for s in slots:
		if not want_slots.has(s):
			problems.append("ruin slot %s has no mark" % s)
	for s in want_slots:
		if not slots.has(s):
			problems.append("mark slot %s was not laid out" % s)
	var keys := {}
	var shared_keys := 0
	for m in marks:
		if keys.has(_key(m)):
			shared_keys += 1   # two marks of one cell, year and kind share a site key; each still has its own slot
			if shared_keys <= 3:
				print("    shared key ", _key(m), ": cause ", int(m["cause"]), ", ", String(m["people_name"]), ", record ", int(m["record"]))
		keys[_key(m)] = true
	for k in places.ruin_sites:
		if not keys.has(k):
			problems.append("ruin site %s has no mark" % k)
	for m in drawn:
		if not places.ruin_sites.has(_key(m)):
			problems.append("drawn mark %s has no site" % _key(m))
	# 3. Every drawn ruin can be pointed at, and says something.
	view._sync_old_sites(main.state)
	_shared._camera(main.region_view.target, 0.0035, 0.0, 35.0)
	view.sync(main.state)
	var listed := {}
	for m in view._site_list:
		listed[_key(m)] = true
	if main.region_view.active:
		for m in drawn:
			if not listed.has(_key(m)):
				problems.append("drawn mark %s cannot be pointed at (not in the site list)" % _key(m))
		if view._site_points.size() != view._site_list.size():
			problems.append("site points %d against %d sites" % [view._site_points.size(), view._site_list.size()])
	for m in drawn:
		if SocietyView.ruin_title(m) == "" or SocietyView.ruin_lines(m).size() < 3:
			problems.append("drawn mark %s has a thin tip" % _key(m))
	print("  %s: %d marks, %d drawn, %d ruin slots, %d sites, %d record entries no longer held; %d problems" % [
		label, marks.size(), drawn.size(), slots.size(), places.ruin_sites.size(), no_entry, problems.size()])
	for p in problems.slice(0, 20):
		print("    FAIL ", p)
	_failed += problems.size()
	_notes[label] = {"marks": marks.size(), "shared_site_keys": shared_keys, "drawn": drawn.size(), "slots": slots.size(), "sites": places.ruin_sites.size(),
		"entries_not_held": no_entry, "problems": problems.slice(0, 20)}


func _check() -> void:
	await _check_once("at the save")
	var target := float(main.state["era_years"]) + 200.0
	var home: Vector3 = main.region_view.target
	# Two centuries of a large world at the top speed take minutes of wall time; the limit only stops a hang.
	if await _advance_to(target, 600.0):
		# A war or an eruption that stopped time took the view to its place, and to orbit when the place
		# lay outside the close-up: come back to where the check began, as a player would.
		if not main.region_view.active:
			main.region_view.enter(false)
		_shared._camera(home, 0.0035, 0.0, 35.0)
		# Lay the view out again from the state now: what stood before may be stale, and nothing is queued yet.
		await _shared._settle()
		main.society_view.sync(main.state)
		await _check_once("200 years later")
	else:
		print("  FAIL the clock did not reach +200 years")
		_failed += 1


# The window's frame saved at 1600 px wide (a fifth less than the window: the captures stay small).
func _shot(name: String) -> void:
	await RenderingServer.frame_post_draw
	var img: Image = main.get_viewport().get_texture().get_image()
	img.resize(1600, int(round(float(img.get_height()) * 1600.0 / img.get_width())), Image.INTERPOLATE_LANCZOS)
	var path := dir.path_join(name + ".png")
	img.save_png(path)
	print("saved ", path)
