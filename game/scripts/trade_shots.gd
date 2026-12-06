# Sprint 11 captures (--trade-shots=<dir> --save=<path> --stage=<name>): the
# trade overhaul on the default world, from the walkthrough's saves
# (tools/the-trade-overhaul.ps1 writes them: one seeded run, paused).
#   --stage=before   year 220, before anyone sails: the homeland and the
#                    south-west coast, regional; routes go over land only
#   --stage=open     year 258: the crossing south-west of the homeland, with
#                    boats; the pointer on the crossing and on the village
#                    that sends the timber
#   --stage=storms   year 260, two years into a storm spell forced on the
#                    sea: the same views; the closed crossing on the pointer
#   --stage=land     the close-up land (sprint 10's views), interface hidden
#   --stage=float-<tag>  the playtest's floating villages and rivers: low,
#                    close views across the homeland's villages and rivers
#                    and the hills, interface hidden (run once per build)
# Shares sprint 10's helpers (loading, looking, shooting).
extends "res://scripts/land_shots.gd"


func _group(id: int) -> Dictionary:
	for g in main.state["society"]["groups"]:
		if int(g["id"]) == id:
			return g
	return {}


# The crossing: the busiest pair of villages that trade by sea (open or lately closed).
func _crossing() -> Dictionary:
	var pairs := TradeView.pairs_of(main.state["society"].get("routes", []), float(main.state["time_years"]))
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


func _trade(stage: String) -> void:
	var so: Dictionary = main.state["society"]
	var open := 0
	var sea := 0
	for r in so.get("routes", []):
		if r.get("open", false):
			open += 1
			if float(r.get("sea_days", 0.0)) > 0.0:
				sea += 1
	print("trade shots: year %d, %d open routes, %d by sea" % [_year(), open, sea])
	var home: Vector3 = main.region_view.center
	var p := _crossing()
	var at: Vector3 = offset(home, 225.0, 190.0)
	if not p.is_empty():
		at = _sea_point(p)
		var a := _group(int(p["a"]))
		var b := _group(int(p["b"]))
		print("  the crossing: %s <-> %s" % [a.get("place", "?"), b.get("place", "?")])
	# Regional, interface hidden, then with the pointer on the crossing.
	await look(at, 0.10, 225.0, 52.0)
	quiet()
	main.ui.visible = false
	await _shot("trade_%s_regional" % stage)
	main.ui.visible = true
	await look(at, 0.045, 225.0, 46.0)
	quiet()
	main.ui.visible = false
	await _shot("trade_%s_close" % stage)
	main.ui.visible = true
	if not p.is_empty():
		_tip_at(at)
		await _shot("trade_%s_route_tip" % stage, 10)
		main.ui.part2.tip_frozen = false
		# The village that sends the most across.
		var sender := -1
		var most := -1.0
		for r in p["routes"]:
			if float(r.get("total", 0.0)) > most:
				most = float(r.get("total", 0.0))
				sender = int(r["from"])
		var g := _group(sender)
		if not g.is_empty():
			quiet()
			_tip_at(SocietyView.village_direction(g))
			await _shot("trade_%s_village_tip" % stage, 10)
			main.ui.part2.tip_frozen = false


func _float(stage: String) -> void:
	var home: Vector3 = main.region_view.center
	var views := [
		["home", home, 0.03, 30.0, 22.0],
		["river_east", offset(home, 80.0, 70.0), 0.025, 260.0, 20.0],
		["hills", offset(home, 315.0, 140.0), 0.03, 315.0, 22.0],
	]
	for v in views:
		await look(v[1], v[2], v[3], v[4])
		quiet()
		main.ui.visible = false
		await _shot("%s_%s" % [stage, v[0]])
		main.ui.visible = true


func run(main_node: Node, out_dir: String, save_path: String, stage: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	if stage == "land":
		await _land()
	elif stage.begins_with("float"):
		await _float(stage)
	else:
		await _trade(stage)
	print("trade shots done, year %d" % _year())
