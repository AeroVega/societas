# Finds where the drawn water breaks down on the loaded world, for `--settlement-shots --stage=water`
# (tools/water-shots.ps1): cliffs at river mouths, rivers that climb, lake beds the sea's shader could take
# over, and homes standing in water. It reads the terrain tiles the view draws, so it measures what is seen.
# Writes <dir>/water.json (every finding, worst first) and prints one line a kind.
extends RefCounted

const MOUTHS := 260
const TOWNS := 500
const TILE_LEVEL := 10          # about 10 km a tile
const TOWN_LEVEL := 15          # about 10 m between vertices

var main: Node
var _tiles := {}
var _side := 33
var _sea := 0.0
var _km := 6371.0


func run(main_node: Node, dir: String) -> void:
	main = main_node
	_side = main.region_view.side
	_sea = float(main.state["params"]["ocean_level_m"])
	_km = float(main.state["params"]["radius_km"])
	var r: Dictionary = main.sim.get_rivers()
	var out := {"seed": main.state.get("seed", 0), "mouths": _mouths(r), "climbs": _climbs(r), "lakes": _lakes(), "towns": _towns(), "ports": main.sim.get_sea_landings().map(func(l: Dictionary) -> Dictionary: return {"group": l["group_id"], "busy": l["busy"], "from": _v(l["land"]), "sea": _v(l["sea"]), "inland_m": _inland(l["land"], l["sea"])})}
	if main.sim.has_method("survey_rivers"):  # (a build from before the drawn rivers had beds of their own has none)
		out["drawn"] = _drawn(main.sim.survey_rivers())
	var f := FileAccess.open(dir.path_join("water.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(out))
	f.close()
	var cliffs := 0
	for m in out["mouths"]:
		cliffs += int(float(m["step_m"]) > 6.0)
	var in_water := 0
	for t in out["towns"]:
		in_water += int(t["wet"])
	print("SETTLEMENTS water: %d of %d river mouths fall more than 6 m to the sea (worst %.0f m); %d of %d reaches climb; %d lakes have beds under the sea's level; %d homes of %d towns stand in water" % [
		cliffs, out["mouths"].size(), out["mouths"][0]["step_m"] if not out["mouths"].is_empty() else 0.0,
		out["climbs"].size(), r["from"].size(), out["lakes"].size(), in_water, out["towns"].size()])


# The drawn ground's height above the sea, metres as in life, going in from the shore.
func _inland(land: Vector3, sea: Vector3) -> Array:
	var bank := land
	var off := sea
	for i in 14:
		var mid := (bank + off).normalized()
		if _height(mid) > 0.0:
			bank = mid
		else:
			off = mid
	var axis := sea.cross(land).normalized()
	var out := []
	for km in [0.05, 0.15, 0.4, 1.0, 2.0, 4.0, 8.0, 14.0]:
		out.append(snappedf(_height(bank.rotated(axis, km / _km)), 0.1))
	return out


func _height(d: Vector3) -> float:
	var tile := _tile(d, 14)
	if tile.is_empty():
		return 0.0
	var k: int = clampi(roundi(tile["v"] * (_side - 1)), 0, _side - 1) * _side + clampi(roundi(tile["u"] * (_side - 1)), 0, _side - 1)
	return (tile["custom"] as PackedFloat32Array)[k * 4 + 3] - _sea


func _drawn(d: Dictionary) -> Dictionary:
	var out := {"segments": d["segments"]}
	var climbs := 0
	for m in d["climbs_m"]:
		climbs += int(m > 0.5)
	var steps := 0
	var leaps := 0  # streams that fall off a sea cliff, as they are meant to
	for i in d["steps_m"].size():
		if d["steps_m"][i] > 3.0:
			if d["widths_m"][i] < 72.0:
				leaps += 1
			else:
				steps += 1
				print("  step ", snappedf(d["steps_m"][i], 0.1), " m, river ", roundi(d["widths_m"][i]), " m wide at ", _v(d["mouths"][i]))
	print("SETTLEMENTS drawn rivers: %d of %d mouths step more than 3 m in their bed (and %d streams leap off a cliff); %d of %d reaches climb; %d falls, %d deltas, %d sea cliffs; %d segments" % [
		steps, d["steps_m"].size(), leaps, climbs, d["climbs_m"].size(), d["falls"].size(), d["deltas"].size(), d["cliffs"].size(), d["segments"]])
	for pair in [["mouths", "steps_m"], ["falls", "falls_m"], ["deltas", "arms"], ["cliffs", "cliffs_m"]]:
		var list := []
		for i in d[pair[0]].size():
			list.append({"dir": _v(d[pair[0]][i]), "from": _v(d[pair[0] + "_from"][i]), "size": snappedf(d[pair[1]][i], 0.01)})
		list.sort_custom(func(p: Dictionary, q: Dictionary) -> bool: return p["size"] > q["size"])
		out[pair[0]] = list.slice(0, 60)
	return out


func _mouths(r: Dictionary) -> Array:
	var found := []
	for i in r["from"].size():
		if r["mouth"][i] != 0:
			found.append(i)
	found.sort_custom(func(a: int, b: int) -> bool: return r["flow_km3"][a] > r["flow_km3"][b])
	var out := []
	for i in found.slice(0, MOUTHS):
		var a: Vector3 = r["from"][i]
		var b: Vector3 = r["to"][i]
		var worst := 0.0
		var at := a
		# Along the reach, the tile where the land meets the sea has the step.
		for t in [0.3, 0.45, 0.6, 0.75]:
			var hit := _step(a.slerp(b, t))
			if float(hit[0]) > worst:
				worst = hit[0]
				at = hit[1]
		out.append({"dir": _v(at), "step_m": worst, "flow": r["flow_km3"][i], "from": _v(a), "to": _v(b)})
	out.sort_custom(func(p: Dictionary, q: Dictionary) -> bool: return p["step_m"] > q["step_m"])
	return out


# The highest ground beside the sea in a tile: [metres above the sea, where].
func _step(d: Vector3) -> Array:
	var tile := _tile(d, TILE_LEVEL)
	if tile.is_empty():
		return [0.0, d]
	var h: PackedFloat32Array = tile["custom"]
	var best := 0.0
	var at := 0
	for j in _side - 1:
		for i in _side - 1:
			var k := j * _side + i
			for n in [k + 1, k + _side]:
				var lo := minf(h[k * 4 + 3], h[n * 4 + 3])
				var hi := maxf(h[k * 4 + 3], h[n * 4 + 3])
				if lo <= _sea and hi - _sea > best:
					best = hi - _sea
					at = k
	return [best, ((tile["points"] as PackedVector3Array)[at] + (tile["anchor"] as Vector3)).normalized()]


func _climbs(r: Dictionary) -> Array:
	var out := []
	for i in r["from"].size():
		if r["passage"][i] == 4:
			continue  # across a lake
		var a: Vector3 = r["from"][i]
		var b: Vector3 = r["to"][i]
		var rise := _elev(b) - _elev(a)
		if rise > 1.0:
			out.append({"dir": _v(a.slerp(b, 0.5)), "rise_m": rise, "flow": r["flow_km3"][i], "from": _v(a), "to": _v(b)})
	out.sort_custom(func(p: Dictionary, q: Dictionary) -> bool: return p["rise_m"] > q["rise_m"])
	return out


func _elev(d: Vector3) -> float:
	return main.sim.cell_info(main.sim.cell_at(d))["elevation_m"]


# Lakes with a drawn bed under the sea's level, where the sea's shader could show in them, one entry a lake.
func _lakes() -> Array:
	var tex: PackedByteArray = main.sim.get_texture_lake()
	var lakes := {}
	for c in tex.size() / 8:
		var level := tex.decode_half(c * 8)
		if tex.decode_half(c * 8 + 6) < 0.9 or level > _sea + 40.0:
			continue
		var key := "%.2f|%.2f" % [level, tex.decode_half(c * 8 + 4)]
		if not lakes.has(key):
			lakes[key] = {"level_m": level - _sea, "km2": pow(10.0, tex.decode_half(c * 8 + 4)), "cells": 0, "under": 0}
		lakes[key]["cells"] += 1
		if int(lakes[key]["cells"]) % 3 != 1 or int(lakes[key]["cells"]) > 240:
			continue
		var d: Vector3 = main.sim.cell_center(c)
		var tile := _tile(d, 8)
		if tile.is_empty():
			continue
		var k: int = roundi(tile["v"] * (_side - 1)) * _side + roundi(tile["u"] * (_side - 1))
		if (tile["custom"] as PackedFloat32Array)[k * 4 + 3] <= _sea and (tile["edge"] as PackedFloat32Array)[k * 4 + 3] > 0.0:
			lakes[key]["under"] += 1
			lakes[key]["dir"] = _v(d)
	var out := lakes.values().filter(func(l: Dictionary) -> bool: return int(l["under"]) > 0)
	out.sort_custom(func(p: Dictionary, q: Dictionary) -> bool: return p["under"] > q["under"])
	return out


func _towns() -> Array:
	var groups: Array = main.groups().duplicate()
	groups.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a["population"] > b["population"])
	var out := []
	for g in groups:
		if out.size() >= TOWNS:
			break
		var plan: Dictionary = main.sim.town_plan(int(g["id"]), -1)
		if plan.is_empty():
			continue
		var site: Vector3 = plan["site"]
		var f := RegionView.frame_at(site)
		var homes: PackedFloat32Array = plan["homes"]
		var wet := 0
		var lived := int(plan["lived"])
		var reach := 0.0
		for i in lived:
			reach = maxf(reach, Vector2(homes[i * 7], homes[i * 7 + 1]).length())
			if _wet(_offset(site, f, homes[i * 7], homes[i * 7 + 1])):
				wet += 1
		var shore := 1e9     # metres to the nearest water, by eight rays
		for a in 16:
			for m in [30.0, 80.0, 160.0, 300.0, 500.0, 800.0, 1300.0]:
				if m < shore and _wet(_offset(site, f, m * cos(a * TAU / 16), m * sin(a * TAU / 16))):
					shore = m
		out.append({"id": g["id"], "name": g.get("name", ""), "dir": _v(site), "pop": int(g["population"]), "homes": lived,
			"wet": wet, "shore_m": shore if shore < 1e8 else -1.0, "reach_m": reach, "on_river": g.get("on_river", false)})
	out.sort_custom(func(p: Dictionary, q: Dictionary) -> bool: return p["wet"] > q["wet"])
	return out


func _offset(site: Vector3, f: Array, x: float, y: float) -> Vector3:
	var m := 0.001 / _km
	return (site + (f[2] as Vector3) * (x * m) + (f[1] as Vector3) * (y * m)).normalized()


func _wet(d: Vector3) -> bool:
	var tile := _tile(d, TOWN_LEVEL)
	if tile.is_empty():
		return false
	var k: int = clampi(roundi(tile["v"] * (_side - 1)), 0, _side - 1) * _side + clampi(roundi(tile["u"] * (_side - 1)), 0, _side - 1)
	return (tile["custom"] as PackedFloat32Array)[k * 4 + 3] <= _sea or (tile["edge"] as PackedFloat32Array)[k * 4 + 3] > 0.0


# The drawn tile over a direction (kept), with where in it the direction falls (u, v from 0 to 1).
func _tile(d: Vector3, level: int) -> Dictionary:
	var c := Vector3(d.x, -d.z, d.y)    # the core's frame
	var a := c.abs()
	var face := 0
	var p := Vector2.ZERO
	if a.x >= a.y and a.x >= a.z:
		face = 0 if c.x >= 0.0 else 1
		p = Vector2(c.y if face == 0 else -c.y, c.z) / a.x
	elif a.y >= a.z:
		face = 2 if c.y >= 0.0 else 3
		p = Vector2(-c.x if face == 2 else c.x, c.z) / a.y
	else:
		face = 4 if c.z >= 0.0 else 5
		p = Vector2(c.x, c.y if face == 4 else -c.y) / a.z
	var n := 1 << level
	var uv := (Vector2(atan(p.x), atan(p.y)) * (4.0 / PI) + Vector2.ONE) * 0.5 * n
	var tx := clampi(int(uv.x), 0, n - 1)
	var ty := clampi(int(uv.y), 0, n - 1)
	var key := Vector4i(face, level, tx, ty)
	if not _tiles.has(key):
		var built: Dictionary = main.sim.build_terrain_tile_arrays(face, level, tx, ty, _side, RegionView.EXAGGERATION)
		main.sim.discard_terrain_tile(built.get("key", 0))
		var arrays: Array = built.get("arrays", [])
		if arrays.is_empty() or arrays[Mesh.ARRAY_VERTEX] == null:
			_tiles[key] = {}
		else:
			_tiles[key] = {"points": arrays[Mesh.ARRAY_VERTEX], "custom": arrays[Mesh.ARRAY_CUSTOM0], "edge": arrays[Mesh.ARRAY_CUSTOM1], "anchor": built["anchor"]}
	if _tiles[key].is_empty():
		return {}
	var out: Dictionary = _tiles[key].duplicate()
	out["u"] = uv.x - tx
	out["v"] = uv.y - ty
	return out


func _v(d: Vector3) -> Array:
	return [snappedf(d.x, 0.000001), snappedf(d.y, 0.000001), snappedf(d.z, 0.000001)]
