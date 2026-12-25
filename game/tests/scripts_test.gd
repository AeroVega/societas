# Loads every script of the game, so that one that doesn't compile fails in
# seconds and not minutes into the play-scene test. Run by tools/smoke-test.ps1:
#   godot --headless --path game --script res://tests/scripts_test.gd
extends SceneTree


func _initialize() -> void:
	# Deferred: scripts that name the Game autoload compile only once it is there.
	_run.call_deferred()


func _run() -> void:
	print("Societas script check")
	var count := 0
	var failed := 0
	var folders := ["res://"]
	while not folders.is_empty():
		var folder: String = folders.pop_back()
		for sub in DirAccess.get_directories_at(folder):
			if not sub.begins_with("."):
				folders.append(folder.path_join(sub))
		for file in DirAccess.get_files_at(folder):
			if file.get_extension() != "gd":
				continue
			count += 1
			var script := load(folder.path_join(file)) as GDScript
			# A script with an error may still load; then it can't be instantiated.
			if script == null or not (script.can_instantiate() or script.is_abstract()):
				print("  FAIL  %s doesn't compile" % folder.path_join(file))
				failed += 1
	if count == 0:
		print("  FAIL  no scripts found")
		failed += 1
	print("  %d scripts loaded" % (count - failed))
	print("PASS" if failed == 0 else "FAILED: %d" % failed)
	quit(0 if failed == 0 else 1)
