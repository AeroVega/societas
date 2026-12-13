# Tool runs (benchmark, screenshots, review kit) pass command-line
# arguments and go straight to the default planet.
class_name TitleScreen
extends Control

const Stories := preload("res://scripts/ui/aru_stories.gd")
var _first: Button
var _menu: VBoxContainer
var _overlay: CenterContainer


func _ready() -> void:
	if Game.automated:
		Game.start_new.call_deferred(Game.default_config())
		return
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(preload("res://scripts/ui/first_light.gd").new())

	var center := CenterContainer.new()
	center.resized.connect(_fit.bind(center))
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(center)
	_menu = VBoxContainer.new()
	_menu.add_theme_constant_override("separation", 12)
	_menu.custom_minimum_size = Vector2(360, 0)
	center.add_child(_menu)
	var title := Label.new()
	title.text = "SOCIETAS"
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title.add_theme_font_size_override("font_size", 64)
	title.add_theme_color_override("font_color", UiTheme.TEXT)
	_menu.add_child(title)
	var sub := UiTheme.note("Shape a planet. Decide who gets the rain.")
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	sub.add_theme_color_override("font_color", Color("ffdbac"))
	sub.add_theme_font_size_override("font_size", 15)
	sub.add_theme_constant_override("outline_size", 4)
	sub.add_theme_color_override("font_outline_color", Color("171726be"))
	_menu.add_child(sub)
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(0, 24)
	_menu.add_child(gap)
	var items := [["New game", Game.go_to_new_game], ["Load game", _show_load], ["Options", _show_options],
			["Quit", Game.quit_game]]
	if Stories.available():
		items.push_front(["Stories of the Aru", _show_stories])
	for item in items:
		var b := UiTheme.button(item[0], item[1])
		b.custom_minimum_size = Vector2(0, 44)
		b.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 3)
		if _first == null:
			_first = b
			if item[1] == _show_stories:
				b.add_theme_color_override("font_color", UiTheme.ACCENT)
		b.add_theme_stylebox_override("normal", UiTheme._box(Color("0c1727dd"), Color("ffe2af3b"), 4))
		b.add_theme_stylebox_override("hover", UiTheme._box(Color("313143"), UiTheme.ACCENT, 4))
		_menu.add_child(b)
	_first.grab_focus()

	_overlay = CenterContainer.new()
	_overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_overlay.visible = false
	add_child(_overlay)
	_overlay.resized.connect(_fit.bind(_overlay))

	var version := UiTheme.note(build_text())
	version.name = "BuildLabel"
	version.autowrap_mode = TextServer.AUTOWRAP_OFF
	version.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT, Control.PRESET_MODE_MINSIZE, 16)
	add_child(version)
	if Game.ui_panel == "stories" or Game.story_error != "":
		_show_stories()
	elif Game.ui_panel == "load":
		_show_load()
	elif Game.ui_panel == "options":
		_show_options()
	elif Game.ui_panel == "controls":
		_show_options()
		(_overlay.get_child(_overlay.get_child_count() - 1) as OptionsPanel).show_controls()


# The commit this build came from (stamped into the simulation library when it
# is built), so a playtest can be matched to its build.
static func build_text() -> String:
	if not ClassDB.class_exists("SimCore"):
		return "Build unknown: the simulation library is missing"
	var info: Dictionary = SimCore.build_info()
	var text := "Build %s" % String(info.get("sha", "unknown"))
	if String(info.get("date", "")) != "":
		text += " · " + String(info["date"])
	if info.get("dirty", false):
		text += " · with uncommitted changes"
	return text


func _fit(container: CenterContainer) -> void:
	if container == _overlay and (_overlay.get_child_count() == 0 or not _overlay.get_child(-1) is Stories):
		container.scale = Vector2.ONE
		return
	var k := minf(container.size.x / 1200, container.size.y / 780)
	container.pivot_offset = container.size * 0.5
	container.scale = Vector2.ONE * clampf(k, 0.85, 1.6)


func _show_panel(panel: Control) -> void:
	for c in _overlay.get_children():
		c.queue_free()
	_overlay.add_child(panel)
	_fit(_overlay)
	_overlay.visible = true
	_menu.visible = false
	UiMotion.reveal(panel)


func _close_panel() -> void:
	_overlay.visible = false
	for c in _overlay.get_children():
		c.queue_free()
	Game.story_slots(false)
	UiMotion.reveal(_menu)
	_first.grab_focus()


func _show_stories() -> void:
	Game.story_slots(false)
	var book := Stories.new()
	book.closed.connect(_close_panel)
	book.resume.connect(_story_saves)
	_show_panel(book)
	if Game.story_error != "":
		book._status.text = Game.story_error
		Game.story_error = ""


func _story_saves() -> void:
	Game.story_slots(true)
	var p := LoadPanel.new("Story saves", "Continue")
	p.slot_chosen.connect(Game.start_load)
	p.closed.connect(_show_stories)
	_show_panel(p)


func _show_load() -> void:
	var p := LoadPanel.new()
	p.slot_chosen.connect(func(slot): Game.start_load(slot))
	p.closed.connect(_close_panel)
	_show_panel(p)


func _show_options() -> void:
	var p := OptionsPanel.new()
	p.closed.connect(_close_panel)
	_show_panel(p)


func _unhandled_input(event: InputEvent) -> void:
	if Controls.pressed(event, "cancel") and _overlay.visible:
		if not OptionsPanel.close_page(_overlay):
			_close_panel()
		get_viewport().set_input_as_handled()
