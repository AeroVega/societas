# How the places, roads, rivers and harbours of the loaded world stand on its land as drawn, for
# `--settlement-shots --stage=ground` (tools/settlement-shots.ps1). Writes <dir>/ground.json and prints one
# line a kind. Everything is measured in drawn metres by SimCore.survey_ground, with the rules of
# sim/buildable.h; see docs/sprints/terrain-believability.md for what the numbers mean.
extends RefCounted

const ROAD_MOST := 0.50      # buildable::kRoadMostGrade
const UPHILL_M := 3.0        # a river that climbs more than this, as drawn, is seen to
const SHORE_BACK_KM := 0.09  # buildable::kShoreBackM
const SHORE_GRADE := 0.30    # buildable::kShoreGrade
const SETTLE_KM := 1.2
const MOST_PORTS := 14

var main: Node


func run(main_node: Node, dir: String, groups: String, shots: RefCounted) -> void:
	main = main_node
	# The roads are laid once the camera is near enough to show them.
	var towns: Array = main.groups().duplicate()
	towns.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a["population"] > b["population"])
	if not towns.is_empty():
		main.rig.frame(shots._place_of({"group": towns[0]["id"]}), 60.0 / _planet_km(), 0.0, deg_to_rad(60.0))
		var deadline := Time.get_ticks_msec() + 30000
		while main.sim.get_trade_road_edges().is_empty() and Time.get_ticks_msec() < deadline:
			await main.get_tree().create_timer(0.25).timeout
	var started := Time.get_ticks_msec()
	var world: Dictionary = main.sim.survey_ground()
	print("SETTLEMENTS ground: surveyed in %d ms" % (Time.get_ticks_msec() - started))
	var out := {"seed": main.state.get("seed", 0), "year": main.state["era_years"]}
	for kind: String in world:
		var rows := {}
		for column: String in world[kind]:
			var values = world[kind][column]
			rows[column] = Array(values).map(_lat_lon) if values is PackedVector3Array else Array(values)
		out[kind] = rows
	_say(world)
	out["shores"] = _shores(shots)
	if groups != "":
		out["visited"] = []
		for id in _asked(groups):
			out["visited"].append(await _visit(id, shots))
		_say_visits(out["visited"])
	var f := FileAccess.open(dir.path_join("ground.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(out))
	f.close()


static func _lat_lon(d: Vector3) -> Array:
	return [snappedf(rad_to_deg(asin(clampf(d.y, -1.0, 1.0))), 0.0001), snappedf(rad_to_deg(atan2(-d.z, d.x)), 0.0001)]


func _say(world: Dictionary) -> void:
	var p: Dictionary = world.get("places", {})
	var towns := 0
	var short := 0
	var homes := 0
	var missing := 0
	for i in (p["group"] as PackedInt32Array).size() if not p.is_empty() else 0:
		towns += 1
		homes += p["homes"][i]
		missing += p["homes"][i] - p["planned"][i]
		short += int(p["planned"][i] < p["homes"][i])
	print("SETTLEMENTS ground: %d of %d places have no room for all their homes; %d of %d homes have no plot" % [short, towns, missing, homes])
	var r: Dictionary = world.get("roads", {})
	var km := 0.0
	var steep := 0.0
	var cut := 0.0
	for i in (r["km"] as PackedFloat32Array).size() if not r.is_empty() else 0:
		km += r["km"][i]
		steep += r["steep_km"][i]
		cut += r["too_steep_km"][i]
	print("SETTLEMENTS ground: %.0f km of road, %.0f km over the grade a road is meant to keep, %.0f km too steep for any cart" % [km, steep, cut])
	var w: Dictionary = world.get("rivers", {})
	var up := 0
	var worst := 0.0
	var n: int = (w["km"] as PackedFloat32Array).size() if not w.is_empty() else 0
	for i in n:
		up += int(w["up_m"][i] > UPHILL_M)
		worst = maxf(worst, w["up_m"][i])
	print("SETTLEMENTS ground: %d of %d river courses climb more than %.0f m as drawn (worst %.0f m)" % [up, n, UPHILL_M, worst])


# Where every harbour of the world lies, and what the ground does behind it.
func _shores(shots: RefCounted) -> Array:
	var out := []
	var walked := 0
	var cliffs := 0
	var none := 0
	var started := Time.get_ticks_usec()
	for l: Dictionary in main.sim.get_sea_landings():
		var from: Vector3 = shots._place_of({"group": int(l["group_id"])})
		if from == Vector3.ZERO:
			from = l["land"]
		var s: Dictionary = main.sim.find_shore(from, l["sea"])
		var row := {"group": int(l["group_id"]), "from": _lat_lon(from), "found": not s.is_empty()}
		if s.is_empty():
			none += 1
		else:
			row.merge({"at": _lat_lon(s["at"]), "climb_m": s["climb_m"], "gentle": s["gentle"], "walked": s["walked"],
				"along_km": s["along_km"], "away_km": from.angle_to(s["at"]) * _planet_km()})
			walked += int(s["walked"])
			cliffs += int(not s["gentle"])
		out.append(row)
	print("SETTLEMENTS ground: %d harbours, %d of them on a beach along the coast, %d still under a cliff, %d with no shore (%.1f ms each)"
		% [out.size(), walked, cliffs, none, (Time.get_ticks_usec() - started) * 0.001 / maxi(out.size(), 1)])
	return out


# The places named, "ports" for the largest harbours of the world.
func _asked(groups: String) -> PackedInt32Array:
	var ids := PackedInt32Array()
	for word in groups.split(",", false):
		if word != "ports":
			ids.append(int(word))
			continue
		var size := {}
		for g in main.groups():
			size[int(g["id"])] = float(g["population"])
		var ports: Array = main.sim.get_sea_landings().map(func(l: Dictionary) -> int: return int(l["group_id"])).filter(func(id: int) -> bool: return size.has(id))
		ports.sort_custom(func(a: int, b: int) -> bool: return size[a] > size[b] or (size[a] == size[b] and a < b))
		for id: int in ports.slice(0, MOST_PORTS):
			if not ids.has(id):
				ids.append(id)
	return ids


func _say_visits(visited: Array) -> void:
	var ports := 0
	var cliffs := 0
	for v: Dictionary in visited:
		ports += int(v.has("port"))
		cliffs += int(v.has("port") and v["port"]["cliff"])
	print("SETTLEMENTS ground: %d places visited, %d harbours, %d of them under a cliff" % [visited.size(), ports, cliffs])


# Goes down to a place and counts what was built there and what the ground turned away.
func _visit(id: int, shots: RefCounted) -> Dictionary:
	var at: Vector3 = shots._place_of({"group": id})
	if at == Vector3.ZERO:
		return {"group": id}
	PlacesView.placement_log.clear()
	PlacesView.refused_log.clear()
	PlacesView.log_placements = true
	main.rig.frame(at, SETTLE_KM / _planet_km(), 0.0, deg_to_rad(40.0))
	await shots._settle(at)
	PlacesView.log_placements = false
	var built := {}
	for e: Array in PlacesView.placement_log:
		if (e[3] as Vector3).distance_to(at) * _planet_km() < SETTLE_KM:
			var kind := String(e[0]).get_slice("/", 0)
			built[kind] = int(built.get(kind, 0)) + 1
	var refused := {}
	for e: Array in PlacesView.refused_log:
		if (e[2] as Vector3).distance_to(at) * _planet_km() < SETTLE_KM:
			var kind := "%s: %s" % [e[1], String(e[0]).get_slice("/", 0)]
			refused[kind] = int(refused.get(kind, 0)) + 1
	var out := {"group": id, "site": _lat_lon(at), "built": built, "refused": refused}
	var port: Dictionary = main.society_view.places.town_layouts.get(id, {})
	if port.has("port_shore"):
		out["port"] = _port(port["port_shore"], port["pier_tip"])
	print("SETTLEMENTS ground %d: %s" % [id, JSON.stringify(out)])
	return out


# The climb behind a harbour, straight in from its water.
func _port(shore: Vector3, pier_tip: Vector3) -> Dictionary:
	var back := shore.cross(pier_tip).cross(shore).normalized() * -1.0
	var dirs := PackedVector3Array([shore])
	for m in [30.0, 60.0, 90.0, 180.0, 400.0]:
		dirs.append((shore + back * (m * 0.001 / _planet_km())).normalized())
	var h: PackedFloat32Array = main.sim.drawn_heights(dirs)
	for i in h.size():
		h[i] *= RegionView.EXAGGERATION
	return {"at": _lat_lon(shore), "behind_m": Array(h), "grade": maxf(0.0, h[3] - maxf(h[0], 0.0)) / (SHORE_BACK_KM * 1000.0),
		"cliff": h[3] - maxf(h[0], 0.0) > SHORE_GRADE * SHORE_BACK_KM * 1000.0}


func _planet_km() -> float:
	return float(main.state["params"]["radius_km"])
