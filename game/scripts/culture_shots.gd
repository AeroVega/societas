# Knowledge travels captures (--culture-shots=<dir> --save=<path>): opens a
# walkthrough save paused (build/knowledge_travels_y<year>.societas, written by
# the native tool in sim/tests/sim/culture_test.cpp) and frames the villages
# whose culture shows on the ground, the interface hidden (labels off): a
# chief's seat, a palisaded village, a village with canals, one with the
# plough, one with fish racks, one whose people hold a belief, one an elders'
# people; each close up and from a little farther. Then each people's card,
# with the interface, for the inspection layer. Prints what each village shows.
# Shares sprint 10's helpers (loading, looking, shooting).
extends "res://scripts/land_shots.gd"

const NAMES := ["granaries", "canals", "plough", "palisades", "racks"]
const BELIEFS := ["river", "lean years", "guest", "war dead"]


func run_culture(main_node: Node, out_dir: String, save_path: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	var tag := save_path.get_file().get_basename()
	var groups: Array = main.state["society"]["groups"]
	for g in groups:
		print("culture shots: village %d people %d level %d way %d: %s" % [int(g["id"]), int(g.get("people", -1)),
			int(g.get("level", 0)), int(g.get("way", 0)), _describe(g)])
	var picks := {}
	picks["seat"] = _pick(groups, func(g): return g.get("seat", false))
	picks["palisade"] = _pick(groups, func(g): return int(g.get("practices", 0)) & 8)
	picks["canals"] = _pick(groups, func(g): return int(g.get("practices", 0)) & 2)
	picks["plough"] = _pick(groups, func(g): return int(g.get("practices", 0)) & 4)
	picks["racks"] = _pick(groups, func(g): return int(g.get("practices", 0)) & 16)
	picks["belief"] = _pick(groups, func(g): return int(g.get("beliefs", 0)) != 0)
	picks["elders"] = _pick(groups, func(g): return int(g.get("polity", 0)) == 1 and int(g.get("level", 0)) >= 1)
	picks["plain"] = _pick(groups, func(g): return int(g.get("practices", 0)) == 0 and int(g.get("beliefs", 0)) == 0 and int(g.get("level", 0)) >= 1)
	var done := {}
	for k in picks:
		var g: Dictionary = picks[k]
		if g.is_empty():
			print("culture shots: no village for ", k)
			continue
		var id := int(g["id"])
		print("culture shots: %s = village %d (%s)" % [k, id, _describe(g)])
		var at: Vector3 = SocietyView.village_direction(g).normalized()
		for v in [["close", 0.005, 42.0], ["near", 0.01, 50.0]]:
			await look(at, v[1], 20.0, v[2])
			quiet()
			main.ui.visible = false
			await _shot("%s_%s_%s" % [tag, k, v[0]])
			main.ui.visible = true
		done[id] = true
	# The people cards (with the interface): how they decide, what they do and believe.
	for p in main.state["society"]["peoples"]:
		if int(p.get("groups", 0)) <= 0:
			continue
		main.ui.part2.pin_people(int(p["id"]))
		await look(p.get("heart", p["direction"]), 0.12, 0.0, 55.0)
		quiet()
		await _shot("%s_card_people%d" % [tag, int(p["id"])])
		main.ui.part2.pin_people(-1)
	print("culture shots done, year %d" % _year())


func _pick(groups: Array, cond: Callable) -> Dictionary:
	var best: Dictionary = {}
	for g in groups:
		if cond.call(g) and (best.is_empty() or float(g.get("population", 0.0)) > float(best.get("population", 0.0))):
			best = g
	return best


static func _describe(g: Dictionary) -> String:
	var parts: Array = []
	var used := int(g.get("practices", 0))
	for k in NAMES.size():
		if used & (1 << k):
			parts.append(NAMES[k] + (" (stone)" if int(g.get("stone", 0)) & (1 << k) else ""))
	var held := int(g.get("beliefs", 0))
	for b in BELIEFS.size():
		if held & (1 << b):
			parts.append("belief: " + BELIEFS[b])
	parts.append(["bands", "elders", "chief"][clampi(int(g.get("polity", 0)), 0, 2)] + (" (seat)" if g.get("seat", false) else ""))
	return ", ".join(parts)
