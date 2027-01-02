# Pictures of experimental worlds of early peoples beside the game's own (--dawn-shots=<dir>
# --saves=<name>:<path>,<name>:<path> [--advance=<years>,<years>]; docs/sprints/dawn-of-peoples.md). Each save is taken
# over its peoples' whole country, over its thickest part, and close by one community of each way of living there. A
# save of the game's own world is taken from where the experimental one before it was. --advance then plays the last
# save on in the game itself, and takes it again from the same place after each of these spans.
extends RefCounted

var main: Node
var tree: SceneTree
var centre := Vector3.ZERO
var wide := 0.6
var thick := Vector3.ZERO


func run(main_node: Node, opts: Dictionary) -> int:
	main = main_node
	tree = main.get_tree()
	var dir := String(opts["dawn-shots"])
	DirAccess.make_dir_recursive_absolute(dir)
	var shots: RefCounted = load("res://scripts/settlement_shots.gd").new()
	var automation: Node = main.get_node("Automation")
	for item in String(opts["saves"]).split(","):
		var name := item.get_slice(":", 0)
		if not await automation._load_still(item.substr(name.length() + 1)):
			return 1
		main.name_dialog.hide()
		main.name_dialog.is_open = false
		var view: Dictionary = main.sim.get_dawn_view(Vector3.UP, -1.0, 6)
		var close := {}
		if view["on"]:
			_find(view["dirs"], view["sizes"])
			for i in view["dirs"].size():
				var kind := "%d%d" % [view["how"][i], view["lives"][i]]
				if not close.has(kind) or view["sizes"][i] > close[kind][1]:
					close[kind] = [view["ids"][i], view["sizes"][i]]
		await _take(dir, name + "-country", centre, wide)
		await _take(dir, name + "-region", thick, 0.09)
		for kind: String in close:
			# From afar first: where a community stands is only worked out as the view comes near it.
			var g: Dictionary = main.sim.get_group(close[kind][0])
			for km: float in [6.0, 0.35]:
				var there: Vector3 = main.society_view.visit_site(g).normalized()
				main.sun_hold = shots._sun_of(there, shots.SUN)
				main.rig.frame(there, km / float(main.state["params"]["radius_km"]), 0.0, deg_to_rad(38.0))
				await main.get_node("Automation")._settled()
			await main.get_node("Automation")._save_picture(dir.path_join("%s-near-%s.png" % [name, kind]))
	shots.main = main
	shots.tree = tree
	for years in String(opts.get("advance", "")).split(",", false):
		await shots._advance(float(years), "")
		var now: Dictionary = main.sim.get_dawn_view(Vector3.UP, -1.0, 6)
		print("DAWN year %d: %d people in %d communities" % [floori(main.state["era_years"]), roundi(now.get("people", 0.0)), now.get("dirs", []).size()])
		await _take(dir, "played-year%d" % floori(main.state["era_years"]), thick, 0.12)
	return 0


# The middle of everyone, how far off all of them show, and the community with the most others near it.
func _find(dirs: PackedVector3Array, sizes: PackedFloat32Array) -> void:
	centre = Vector3.ZERO
	for d in dirs:
		centre += d
	centre = centre.normalized()
	var spread := 0.0
	for d in dirs:
		spread = maxf(spread, centre.angle_to(d))
	wide = clampf(spread * 2.4, 0.25, 2.4)
	var most := -1.0
	for d in dirs:
		var near := 0.0
		for o in dirs:
			near += 1.0 if d.angle_to(o) < 0.05 else 0.0
		if near > most:
			most = near
			thick = d


func _take(dir: String, name: String, at: Vector3, distance: float) -> void:
	main.sun_hold = (at + Vector3.UP.cross(at) * 0.5).normalized()
	main.rig.frame(at, distance, 0.0)
	await main.get_node("Automation")._settled()
	await tree.create_timer(1.0).timeout
	await main.get_node("Automation")._save_picture(dir.path_join(name + ".png"))
