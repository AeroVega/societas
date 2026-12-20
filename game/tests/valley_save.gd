# Derive the bridge-era fixture without running a live worker or touching player saves.
extends SceneTree

func _initialize() -> void:
	var sim := SimCore.new()
	var path := ProjectSettings.globalize_path("res://../docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas")
	sim.load_bytes(FileAccess.get_file_as_bytes(path))
	sim.set_paused(true)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	if sim.get_state().get("era_years") != 1100.0:
		push_error("Expected the checked-in year 1100 world")
		quit(1)
		return
	sim.set_speed(SimCore.society_rules().speeds.size() - 1)
	sim.set_paused(false)
	sim.run_ticks_now(60)
	sim.set_paused(true)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var bytes := sim.save_bytes()
	for c in sim.get_river_crossings():
		if c.cell == 86213 and c.kind == 2 and not bytes.is_empty():
			var file := FileAccess.open("res://../build/libam.societas", FileAccess.WRITE)
			if file != null and file.store_buffer(bytes):
				print("Libam bridge, year ", sim.get_state().era_years)
				quit()
				return
	push_error("Could not prepare the Libam bridge save")
	quit(1)
