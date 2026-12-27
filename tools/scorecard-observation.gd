# A late-game replay through the extension, independent of presentation frame rate.
# Arguments are the input save and an output JSON path.
extends SceneTree


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var world := FileAccess.get_file_as_bytes(args[0])
	var results := {}
	for view in ["unobserved", "home", "away", "orbit"]:
		var sim: RefCounted = ClassDB.instantiate("SimCore")
		sim.load_bytes(world)
		sim.run_ticks_now(0)
		sim.fetch_snapshot()
		var start: Dictionary = sim.get_state()
		if not start.get("locked", false) or not start.get("message", "error").is_empty():
			quit(1)
			return
		var home: Vector3 = start.species.direction
		var target := -home if view == "away" else home
		sim.set_attention(0)
		sim.set_speed(9)
		sim.set_paused(false)
		sim.set_watched_cell(sim.cell_at(target) if view in ["home", "away"] else -1)
		if view != "unobserved" and sim.has_method("set_view"):
			sim.call("set_view", target, 1.0 if view == "orbit" else 0.0)
		sim.run_ticks_now(15)
		sim.fetch_snapshot()
		var final_state: Dictionary = sim.get_state()
		var bytes: PackedByteArray = sim.save_bytes()
		var digest := HashingContext.new()
		digest.start(HashingContext.HASH_SHA256)
		digest.update(bytes)
		var elapsed := float(final_state.era_years) - float(start.era_years)
		if bytes.size() < 1000 or elapsed != 15.0 or not final_state.get("message", "error").is_empty():
			push_error("Invalid replay at %s (%f years)" % [view, elapsed])
			quit(1)
			return
		results[view] = digest.finish().hex_encode()
		print(view, " ", elapsed, " years ", results[view])
	var file := FileAccess.open(args[1], FileAccess.WRITE)
	file.store_string(JSON.stringify(results, "  "))
	file.close()
	quit()
