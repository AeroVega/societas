# Sprint 11 captures (--trade-shots=<dir> --save=<path> --stage=<name>): the
# trade overhaul on the default world, from the walkthrough's saves
# (tools/the-trade-overhaul.ps1 writes them: one seeded run, paused).
#   --stage=before   year 400, before anyone sails: the homeland and the
#                    south-west coast, regional; routes go over land only
#   --stage=open     year 418: the busiest sea crossing (sprint 11: south-west), with
#                    boats; the pointer on the crossing and on the village
#                    that sends the timber
#   --stage=storms   year 420, two years into a storm spell forced on the
#                    sea: the same views; the closed crossing on the pointer
#   --stage=river    a recently carried inland water route, with labels off
#   --stage=land     the close-up land (sprint 10's views), interface hidden
#   --stage=salt     the salt tool armed over the dry basins 830 km west of
#                    the homeland (sprint 10's), before a place is picked: the
#                    places it would accept outlined, and the card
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


func _trade(stage: String) -> void:
	var so: Dictionary = main.state["society"]
	var open := 0
	var sea := 0
	for r in main.sim.get_trade_routes():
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


func _salt_hint() -> void:
	main.set_tool(main.REVEAL_TOOL)
	main.set_tool_target(_dir(SALT_CELL))
	await _wait_for(func(): return main.state.get("reveal_preview", {}).get("armed", false), 10.0)
	await look(_dir(SALT_CELL), 0.10, 270.0, 55.0)
	main.set_tool_target(Vector3.ZERO)
	main.rain_hover = Vector3.ZERO
	await tree.create_timer(1.0).timeout
	quiet()
	print("salt hint: %d places" % (main.state["reveal_preview"].get("eligible", PackedVector3Array()) as PackedVector3Array).size())
	main.ui.part2.update(main.state, true)
	await _shot("salt_hint_regional")
	await look(_dir(SALT_CELL), 0.04, 270.0, 50.0)
	quiet()
	main.ui.part2.update(main.state, true)
	await _shot("salt_hint_close")
	main.set_tool(-1)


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


func _river() -> void:
	var initial: float = main.state["era_years"]
	main.set_speed(7)
	main.set_paused(false)
	await _wait_for(func(): return float(main.state.get("era_years", 0.0)) >= initial + 1.0, 20.0)
	main.set_paused(true)
	var best: Dictionary = {}
	var best_score := -1.0
	for r in main.sim.get_trade_routes():
		if not r["open"] or not r["carried_last_season"] or float(r["river_days"]) <= 0.0:
			continue
		var score := log(1.0 + float(r["arrived"]) + float(r["arrived_last"]))
		if float(r["land_days"]) > 0.0:
			score += 30.0  # Prefer a route with a transfer, if this save supplies one.
		if score > best_score:
			best = r
			best_score = score
	if best.is_empty():
		push_error("No river traffic in this save")
		return
	var save_out := dir.path_join("river_traffic.societas")
	var file := FileAccess.open(save_out, FileAccess.WRITE)
	if file == null:
		push_error("Could not write the river capture save")
		return
	file.store_buffer(main.sim.save_bytes())
	file.close()
	if not await load_save(save_out):
		return
	var preserved := false
	for r in main.sim.get_trade_routes():
		if r["id"] == best["id"]:
			preserved = r["open"] and r["path"] == best["path"] and r["modes"] == best["modes"] and r["total"] == best["total"]
	if not preserved:
		push_error("River traffic changed when reopened")
		return
	print("River trade save and reopen preserved route ", best["id"])
	var modes: PackedByteArray = best["modes"]
	var path: PackedVector3Array = best["path"]
	var edge := modes.find(TradeView.TravelMode.RIVER)
	var at := path[edge].slerp(path[edge + 1], 0.25)
	for i in range(1, modes.size()):
		if (modes[i - 1] == TradeView.TravelMode.RIVER) != (modes[i] == TradeView.TravelMode.RIVER):
			at = path[i]
			break
	print("River trade capture: mode sequence %s, route %d, %d path cells" % [str(modes), best["id"], path.size()])
	main.ui.visible = false
	await look(at, 0.078, 218.0, 52.0)
	quiet()
	main.society_view._overlay.visible = false
	main.society_view.trade.drive = 0.025
	await _shot("river_regional")
	await look(at, 0.009, 205.0, 49.0)
	quiet()
	main.society_view._overlay.visible = false
	await _shot("river_landing")


func run(main_node: Node, out_dir: String, save_path: String, stage: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	if stage == "land":
		await _land()
	elif stage == "river":
		await _river()
	elif stage.begins_with("float"):
		await _float(stage)
	elif stage == "salt":
		await _salt_hint()
	else:
		await _trade(stage)
	print("trade shots done, year %d" % _year())
