# The title screen: New game, Load game, Options and Quit, over a quiet
# starfield. Tool runs (benchmark, screenshots, review kit) pass command-line
# arguments and go straight to the default planet.
class_name TitleScreen
extends Control

var _menu: VBoxContainer
var _overlay: CenterContainer


func _ready() -> void:
	if Game.automated:
		Game.start_new.call_deferred(Game.default_config())
		return
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(Starfield.new())

	var center := CenterContainer.new()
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
	var sub := UiTheme.note("Shape a planet. See how its land changes the lives of its people.")
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_menu.add_child(sub)
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(0, 24)
	_menu.add_child(gap)
	for item in [["New game", Game.go_to_new_game], ["Load game", _show_load], ["Options", _show_options],
			["Quit", func(): get_tree().quit()]]:
		var b := UiTheme.button(item[0], item[1])
		b.custom_minimum_size = Vector2(0, 44)
		b.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 3)
		_menu.add_child(b)
	_menu.get_child(_menu.get_child_count() - 4).grab_focus()

	_overlay = CenterContainer.new()
	_overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_overlay.visible = false
	add_child(_overlay)

	var version := UiTheme.note(build_text())
	version.name = "BuildLabel"
	version.autowrap_mode = TextServer.AUTOWRAP_OFF
	version.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT, Control.PRESET_MODE_MINSIZE, 16)
	add_child(version)
	if Game.ui_panel == "load":
		_show_load()
	elif Game.ui_panel == "options":
		_show_options()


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


func _show_panel(panel: Control) -> void:
	for c in _overlay.get_children():
		c.queue_free()
	_overlay.add_child(panel)
	_overlay.visible = true
	_menu.visible = false
	UiMotion.reveal(panel)


func _close_panel() -> void:
	_overlay.visible = false
	for c in _overlay.get_children():
		c.queue_free()
	UiMotion.reveal(_menu)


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
	if event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE and _overlay.visible:
		_close_panel()
		get_viewport().set_input_as_handled()
