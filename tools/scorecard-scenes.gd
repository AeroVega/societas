# Matched stills, outside the timed suite. Run via tools/performance.ps1 -Pictures.
extends SceneTree

var out: String


func _initialize() -> void:
	_run.call_deferred()


func _shot(label: String) -> void:
	await RenderingServer.frame_post_draw
	var file := out.path_join(label + ".png")
	if root.get_texture().get_image().save_png(file) != OK:
		quit(1)
	print("Captured ", file)


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	out = args[0]
	var game := root.get_node("Game")
	game.automated = false
	game.save_dir = "user://test_saves/scorecard_%d/" % OS.get_process_id()
	game.settings_path = game.save_dir + "settings.cfg"
	game.settings.autosave_minutes = 0
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(game.save_dir))
	game.go_to_title()
	while current_scene == null or current_scene.scene_file_path != game.TITLE_SCENE or current_scene._menu.modulate.a < 0.99:
		await process_frame
	await _shot("first-light")
	game.go_to_new_game()
	while current_scene == null or current_scene.scene_file_path != game.NEW_GAME_SCENE:
		await process_frame
	current_scene._seed.value = 1
	current_scene._create()
	for t in [9.0, 23.8, 34.0]:
		while game.formation.t < t:
			await process_frame
		await _shot("formation-%d" % t)
	while game.forming():
		await process_frame
	var main := current_scene
	main.sim.load_bytes(FileAccess.get_file_as_bytes(args[1]))
	main.set_paused(true)
	main._forget_planet()
	while main.state.get("busy", true) or not main.state.get("locked", false):
		await process_frame
	# The diagnostic save predates naming. Let the deferred prompt open,
	# then dismiss it before replaying the film from history.
	await process_frame
	if main.name_dialog.is_open:
		main.name_dialog._close()
	main.society_view.sync(main.state)
	var groups: Array = main.groups()
	var biggest: Dictionary = groups.reduce(func(a, b): return a if a.population >= b.population else b)
	var file := FileAccess.open(out.path_join("village.txt"), FileAccess.WRITE)
	file.store_string(str(biggest.id))
	file.close()
	var journey = main.journey
	var index: int = main.state.eon.chapters.find_custom(func(c): return c.kind == 4)
	if index < 0:
		quit(2)
		return
	main.rig.frame(main.state.species.direction, 1.8, 0.6)
	journey.replay(index)
	while journey.mode != journey.DOWN:
		await process_frame
	for t in [8, 13, 18, 24, 29]:
		while journey.t < journey.passage.way + t:
			await process_frame
		await _shot("forest-%d" % t)
	quit()
