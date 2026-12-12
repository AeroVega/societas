# Rebuild the Aru playtests after tools/export-playtest.ps1.
# godot --headless --path game --script <absolute-path-to-this-file>
extends SceneTree


func _initialize() -> void:
	var out := ProjectSettings.globalize_path("res://").path_join("../build/playtest").simplify_path()
	if not FileAccess.file_exists(out.path_join("Societas.exe")):
		push_error("Export the playtest first.")
		quit(1)
		return
	var sim: RefCounted = ClassDB.instantiate("SimCore")
	sim.new_planet({"seed": 1, "start_mode": "seeded", "presets": {}, "grid_level": 6, "climate_level": 4})
	sim.run_ticks_now(0)
	sim.commit()
	sim.name_species("Aru")
	sim.set_paused(true)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var opening: Dictionary = sim.get_state()
	if not opening.locked or opening.society.groups.is_empty():
		push_error("No opening settlement")
		quit(1)
		return
	var cell: int = opening.society.groups[0].cell
	var bytes: PackedByteArray = sim.save_bytes()
	sim.load_bytes(bytes)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var loaded: Dictionary = sim.get_state()
	if not loaded.message.is_empty() or not loaded.paused or not loaded.locked:
		push_error("Could not reload First Rains")
		quit(1)
		return
	if not _write_start(out, "First Rains", "First-rains.soc", bytes, cell, " --promise"):
		quit(1)
		return

	# A generation of protection begins on the eve of the first split.
	for season in 30:
		sim.next_season()
	sim.light_flame(opening.society.groups[0].id, false)
	# Twelve seasons in, the next two years trade hunger in one home for
	# hunger in another. Only one path sends a new band to the coast.
	for season in 8:
		sim.next_season()
	sim.run_ticks_now(0)
	var earlier: PackedByteArray = sim.save_bytes()
	for season in 4:
		sim.next_season()
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var fire: Dictionary = sim.get_state().society.flame
	if not fire.active or fire.branches != 2 or fire.wait != 0:
		push_error("The handoff is missing")
		quit(1)
		return
	var snapshot: PackedByteArray = sim.save_bytes()
	var candidate: int = sim.get_branches().back().id
	var paths := SimCore.flame_futures(snapshot, candidate)
	if paths.size() != 2 or not paths[0].has("new_site") or paths[1].has("new_site") or paths[0].place == paths[1].place:
		push_error("The two futures no longer tell the intended story.")
		quit(1)
		return
	if not _write_start(out, "Carry the Flame", "Fire.soc", snapshot, cell, " --flame"):
		quit(1)
		return
	if not _spare_bowl(sim, earlier, out, cell):
		push_error("Could not prepare The Spare Bowl")
		quit(1)
		return
	sim.load_bytes(bytes)
	sim.run_ticks_now(0)
	# Two centuries on the same world. The player can return to the same
	# decision without a rewind or any writes to their ordinary save slots.
	for season in 800:
		sim.next_season()
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var later: Dictionary = sim.get_state()
	for group in later.society.groups:
		if group.place.ends_with("of Lilada"):
			if _write_start(out, "The Price of Rain", "Lilada.soc", sim.save_bytes(), group.cell, " --aim-rain"):
				print("All four playtests ready at ", out)
				quit()
				return
	push_error("Could not prepare the Lilada playtest")
	quit(1)


# A different history. Give each new branch a year with the flame, then
# return it home. Stop when the first gift actually travels.
func _spare_bowl(sim: RefCounted, earlier: PackedByteArray, out: String, cell: int) -> bool:
	sim.load_bytes(earlier)
	for season in 200:
		sim.run_ticks_now(0)
		sim.fetch_snapshot()
		var so: Dictionary = sim.get_state().society
		if so.bowl.get("gifts", 0) > 0:
			if sim.first_gift().is_empty():
				return false
			return _write_start(out, "The Spare Bowl", "Bowl.soc", sim.save_bytes(), cell, " --bowl")
		if so.flame.active and so.flame.wait == 0:
			var branches: Array = sim.get_branches()
			var candidate: int = branches.front().id
			for branch in branches:
				if branch.carried < so.flame.year:
					candidate = branch.id
					break
			if candidate != so.flame.bearer:
				sim.light_flame(candidate, true)
		sim.next_season()
	return false


func _write_start(out: String, title: String, save: String, bytes: PackedByteArray, cell: int, args := "") -> bool:
	var file := FileAccess.open(out.path_join(save), FileAccess.WRITE)
	if file == null or not file.store_buffer(bytes):
		return false
	file.close()
	var launch := '@echo off\r\nstart "" "%~dp0Societas.exe" -- --open="%~dp0' + save + '" --look-cell=' + str(cell) + args + '\r\n'
	file = FileAccess.open(out.path_join("Play " + title + ".cmd"), FileAccess.WRITE)
	if file == null or not file.store_string(launch):
		return false
	file.close()
	return true
