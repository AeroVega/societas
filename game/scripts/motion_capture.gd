# Captures the interface motion as frame sequences, for review (automation
# --motion=<dir>, optionally --reduced). Each sequence starts an interaction
# and saves frames at fixed times after it, cropped to the region it moves:
#   menu_open, menu_close   the pause menu
#   hover, press            a menu button under the pointer
#   dropdown                an option list opening
#   help                    the controls overlay
#   slider                  a slider gliding to a value the simulation set (undo)
#   maps                    the map column hiding and showing (Tab)
# Files: <dir>/<sequence>_<ms>.png, and <dir>/report.txt listing them.
extends RefCounted

const TIMES := [0, 33, 66, 100, 150, 220, 320, 500]

var main: Node
var tree: SceneTree
var out := ""
var _report: PackedStringArray = []


func run(main_node: Node, dir: String, reduced: bool) -> void:
	main = main_node
	tree = main.get_tree()
	out = dir
	DirAccess.make_dir_recursive_absolute(out)
	Game.settings.reduce_motion = reduced
	main.set_paused(true)
	await _frames(20)
	var vp := main.get_viewport()
	var full := Rect2(Vector2.ZERO, vp.get_visible_rect().size)
	var centre := Rect2(full.size * Vector2(0.3, 0.22), full.size * Vector2(0.4, 0.56))

	# Frame times with nothing captured: the HUD at rest, then the menu opening.
	await _frame_times("rest")
	main.pause_menu.open()
	await _frame_times("menu opening")
	main.pause_menu.close()
	await _frames(30)
	await _sequence("menu_open", centre, func(): main.pause_menu.open())
	await _frames(30)
	var resume: Button = _find_button(main.pause_menu, "Resume")
	var rect := resume.get_global_rect().grow(18)
	await _sequence("hover", rect, func(): _move_mouse(resume.get_global_rect().get_center()))
	await _sequence("press", rect, func(): _mouse_button(resume.get_global_rect().get_center(), true))
	_mouse_button(resume.get_global_rect().get_center(), false)  # releasing presses Resume
	await _frames(30)
	main.pause_menu.open()
	await _frames(30)
	await _sequence("menu_close", centre, func(): main.pause_menu.close())
	await _frames(30)

	main.pause_menu.open()
	main.pause_menu._show_options()
	await _frames(30)
	var options: OptionsPanel = main.pause_menu._overlay.get_child(0)
	var dropdown: OptionButton = options._autosave
	var drop_rect := dropdown.get_global_rect()
	var region := Rect2(drop_rect.position - Vector2(20, 20), Vector2(drop_rect.size.x + 40, 260))
	_move_mouse(drop_rect.get_center())
	await _sequence("dropdown", region, func(): dropdown.show_popup())
	dropdown.get_popup().hide()
	main.pause_menu.close()
	await _frames(30)

	await _sequence("help", centre, func(): main.ui.toggle_help())
	main.ui.toggle_help()
	await _frames(30)

	var tilt: HSlider = main.ui._sliders["tilt"]
	var slider_rect := tilt.get_global_rect().grow(16)
	slider_rect.position.y -= 24
	slider_rect.size.y += 24
	var before: float = main.state["params"]["axial_tilt_deg"]
	main.set_params({"axial_tilt_deg": before + 2.5})
	await _frames(40)
	await _sequence("slider", slider_rect, func(): main.undo())
	await _frames(30)

	var maps_rect := Rect2(Vector2(full.size.x - 1100, 0), Vector2(1100, full.size.y * 0.6))
	main.ui.show_inspector(true)  # the inspector moves with the column
	await _sequence("maps_hide", maps_rect, func(): main.ui.toggle_minimaps())
	await _sequence("maps_show", maps_rect, func(): main.ui.toggle_minimaps())
	var f := FileAccess.open(out.path_join("report.txt"), FileAccess.WRITE)
	f.store_string("\n".join(_report) + "\n")
	print("motion frames in ", out)


func _frame_times(what: String) -> void:
	var t0 := Time.get_ticks_usec()
	var worst := 0.0
	var last := t0
	for i in 20:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		worst = maxf(worst, (now - last) / 1000.0)
		last = now
	_report.append("frame time, %s: mean %.1f ms, worst %.1f ms" % [what, (last - t0) / 20000.0, worst])


func _frames(n: int) -> void:
	for i in n:
		await tree.process_frame


# Runs the interaction with the engine's clock slowed (tweens and eased
# controls follow it), so the frames land at the intended animation times,
# and saves the frames afterwards.
const SLOW := 0.2


func _sequence(name: String, region: Rect2, start: Callable) -> void:
	await RenderingServer.frame_post_draw
	var shots: Array = [[0, 0.0, _grab(region)]]
	Engine.time_scale = SLOW
	var t0 := Time.get_ticks_usec()
	start.call()
	for ms in TIMES.slice(1):
		while (Time.get_ticks_usec() - t0) / 1000.0 * SLOW < ms:
			await tree.process_frame
		await RenderingServer.frame_post_draw
		shots.append([ms, (Time.get_ticks_usec() - t0) / 1000.0 * SLOW, _grab(region)])
	Engine.time_scale = 1.0
	for shot in shots:
		var path := out.path_join("%s_%03d.png" % [name, shot[0]])
		(shot[2] as Image).save_png(path)
		_report.append("%s  %4d ms (animation time at capture %.0f ms)  %s" % [name, shot[0], shot[1], path.get_file()])


func _grab(region: Rect2) -> Image:
	var img := main.get_viewport().get_texture().get_image()
	var r := Rect2i(region).intersection(Rect2i(Vector2i.ZERO, img.get_size()))
	return img.get_region(r)


func _move_mouse(pos: Vector2) -> void:
	var ev := InputEventMouseMotion.new()
	ev.position = pos
	ev.global_position = pos
	main.get_viewport().warp_mouse(pos)
	main.get_viewport().push_input(ev)


func _mouse_button(pos: Vector2, pressed: bool) -> void:
	var ev := InputEventMouseButton.new()
	ev.position = pos
	ev.global_position = pos
	ev.button_index = MOUSE_BUTTON_LEFT
	ev.pressed = pressed
	main.get_viewport().push_input(ev)


func _find_button(root: Node, text: String) -> Button:
	for n in root.find_children("*", "Button", true, false):
		if (n as Button).text == text:
			return n
	return null
