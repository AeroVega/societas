# Everything needed to see a problem again, in one folder: the picture, the view (view_line.gd), the
# world as a save, what was switched on, and what had just happened. One key writes it (Report a
# problem, F11 unless rebound), in user://bug_reports/<date and time>/:
#
#   screenshot.png    the window as the player saw it
#   view.txt          the view line, and how to open the bundle
#   world.societas    the world, saved as the key was pressed
#   report.json       build, graphics, settings, window, layers, distance handoffs, what was open
#   events.txt        the event trace (event_trace.gd)
#
# `godot --path game -- --bundle=<folder>` opens one, paused at the same view; with --shot=<png> it
# takes the picture again and quits (automation.gd, tools/open-bundle.ps1).
class_name BugBundle
extends RefCounted

const DIR := "user://bug_reports/"
const WORLD := "world.societas"
const KEPT_SETTINGS := ["graphics", "ui_scale", "vsync", "fullscreen", "reduce_motion", "reduce_flashes", "earth_years", "show_sun", "show_moon",
	"show_clouds", "show_labels", "show_routes", "minimaps_shown", "attention", "news_overrides", "developer_mode", "dev_readout",
	"dev_raw_cells", "dev_engine_ranges", "dev_uncapped", "dev_no_stops", "management"]


# Writes a bundle and returns {"dir": its folder, "error": "" or why not}.
static func write(main: Node) -> Dictionary:
	var tree: SceneTree = main.get_tree()
	# The save is asked for first, so it is the moment the key was pressed; the picture is the next one drawn.
	var stamp := Time.get_datetime_string_from_system().replace(":", "-").replace("T", "_")
	var dir := ProjectSettings.globalize_path(DIR.path_join(stamp))
	var more := 1
	while DirAccess.dir_exists_absolute(dir):
		more += 1
		dir = ProjectSettings.globalize_path(DIR.path_join("%s_%d" % [stamp, more]))
	if DirAccess.make_dir_recursive_absolute(dir) != OK:
		return {"dir": dir, "error": "The folder could not be made: %s" % dir}
	var world := dir.path_join(WORLD)
	main.sim.save_to_file(world, "Bug report %s" % stamp, Game.now_text(), "")
	await RenderingServer.frame_post_draw
	var picture: Image = main.get_viewport().get_texture().get_image()
	var view := ViewLine.of(main)
	var report := _report(main)
	var events: String = main.playtest.trace.text()
	if picture == null or picture.save_png(dir.path_join("screenshot.png")) != OK:
		return {"dir": dir, "error": "The picture could not be saved."}
	var from := Time.get_ticks_msec()
	while Time.get_ticks_msec() - from < 60000 and not (String(main.state.get("last_save_path", "")) == world):
		await tree.process_frame
	if not FileAccess.file_exists(world) or not main.state.get("last_save_ok", false):
		return {"dir": dir, "error": "The world could not be saved: %s" % String(main.state.get("last_save_message", "it took too long"))}
	for pair in [["view.txt", "%s\n\nOpen it paused at this view, from the project's folder:\n  tools/open-bundle.ps1 -Bundle \"<this folder>\"\nor take the picture again:\n  tools/open-bundle.ps1 -Bundle \"<this folder>\" -Shot again.png\n" % view],
			["report.json", JSON.stringify(report, "  ", false)], ["events.txt", events]]:
		var f := FileAccess.open(dir.path_join(pair[0]), FileAccess.WRITE)
		if f == null:
			return {"dir": dir, "error": "%s could not be written." % pair[0]}
		f.store_string(pair[1])
		f.close()
	return {"dir": dir, "error": ""}


static func _report(main: Node) -> Dictionary:
	var s: Dictionary = main.state
	var settings := {}
	for key in KEPT_SETTINGS:
		settings[key] = Game.settings[key]
	var window: Window = main.get_window()
	var driver: Dictionary = GraphicsQuality.driver_report()
	return {
		"build": SimCore.build_info(),
		"engine": Engine.get_version_info()["string"],
		"os": OS.get_name(),
		"graphics_card": RenderingServer.get_video_adapter_name(),
		"driver": "%s (%s)" % [driver["rendering_driver"], driver["rendering_method"]],
		"graphics_quality": GraphicsQuality.NAMES[GraphicsQuality.level()],
		"frames_per_second": Engine.get_frames_per_second(),
		"window": [window.size.x, window.size.y],
		"pointer": [window.get_mouse_position().x, window.get_mouse_position().y],
		"settings": settings,
		"day_night": main.ui.day_night_enabled,
		"world": {
			"seed": str(s.get("seed", 0)), "part": 2 if s.get("locked", false) else 1, "mode": main.play_mode(),
			"era_years": s.get("era_years", -1.0), "planet_age_years": s.get("time_years", 0.0), "paused": s.get("paused", false),
			"speed": main.playtest.speed_name(), "speed_index": s.get("speed_index", 0),
		},
		"readout": main.playtest.readout(),
		"layers_off": main.playtest.layers.off.keys(),
		"handoffs_under_way": Handoffs.active(main).map(Handoffs.line),
		"open": {"page": main.ui.shell.showing(), "tool": main.weather_tool, "hand": main.hand.tool, "interface_hidden": main.interface_hidden,
			"pause_menu": main.pause_menu.is_open},
	}


# Puts a bundle's settings, layers and view on, in a world already loaded from it. "" or why not.
static func restore(main: Node, dir: String) -> String:
	var view := ViewLine.parse(FileAccess.get_file_as_string(dir.path_join("view.txt")).get_slice("\n", 0))
	if view.has("error"):
		return view["error"]
	var report = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("report.json")))
	if not report is Dictionary:
		return "report.json can't be read."
	var settings: Dictionary = report.get("settings", {})
	for key in settings:
		# For this run only: nothing is written to the settings file.
		if key in KEPT_SETTINGS and not key in ["fullscreen", "news_overrides"]:
			Game.settings[key] = type_convert(settings[key], typeof(Game.settings[key]))
	Game.apply_ui_scale()
	var window: Array = report.get("window", [])
	if window.size() == 2 and not main.get_window().is_embedded():
		main.get_window().mode = Window.MODE_WINDOWED
		main.get_window().size = Vector2i(int(window[0]), int(window[1]))
	Game.settings_changed.emit()
	main.ui.day_night_enabled = bool(report.get("day_night", true))
	for id in LayerSwitches.ids():
		main.playtest.layers.set_on(id, not id in report.get("layers_off", []))
	ViewLine.go(main, view)
	return ViewLine.differs(main, view)
