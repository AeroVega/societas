# The title: the game's mark and a short menu over the young system the planet will form in
# (scripts/opening/primordial.gd). The first time in a run it opens with a splash: the mark is put
# together on black (opening/emblem.gd), stands while the main scene's heavy parts are read (opening/backstage.gd),
# then moves to its place as the star lights the rocks behind it.
# Tool runs (benchmark, screenshots, review kit) pass command-line
# arguments and go straight to the default planet.
class_name TitleScreen
extends Control

const Stories := preload("res://scripts/ui/aru_stories.gd")
const FADE_S := 1.7         # with Reduce motion the whole mark comes to light instead
const DAWN_S := 2.3         # and goes to its place
const STAND_S := 0.35       # the least it stands still between the two
const STAND_MOST_S := 7.3   # and the longest: what is not read by then is read later
const GLEAM_EVERY := 17.0

static var _splashed := false   # the splash has been seen in this run

var _first: Button
var _menu: VBoxContainer
var _overlay: CenterContainer
var _stage: Primordial
var _emblem: Emblem
var _shade: TextureRect
var _version: Label
var _preparing: Label
var _splash := -1.0         # seconds into the splash; below 0, it is over
var _stood := 0.0
var _dawn := 0.0            # 0 the mark in the middle on black, 1 in its place over the field
var _gleam := 6.0
var _lighting: Tween


func _ready() -> void:
	if Game.automated:
		Game.start_new.call_deferred(Game.default_config())
		return
	theme = OpeningLook.theme()
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var here_before := Game.stage != null and is_instance_valid(Game.stage)
	_stage = Primordial.ensure()
	_stage.move_to(Primordial.title_pose(), 2.6)
	_shade = OpeningLook.shade(0.56, 0.90)
	add_child(_shade)
	_emblem = Emblem.new()
	add_child(_emblem)

	_menu = VBoxContainer.new()
	add_child(_menu)
	_version = UiTheme.note(build_text())
	_version.name = "BuildLabel"
	_version.autowrap_mode = TextServer.AUTOWRAP_OFF
	_version.add_theme_color_override("font_color", Color(OpeningLook.DIM, 0.62))
	_version.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT, Control.PRESET_MODE_MINSIZE, 16)
	add_child(_version)
	_preparing = UiTheme.note("")
	_preparing.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_preparing.add_theme_color_override("font_color", OpeningLook.DIM)
	_preparing.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE, Control.PRESET_MODE_MINSIZE, 36)
	_preparing.hide()
	add_child(_preparing)
	_overlay = CenterContainer.new()
	_overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_overlay.visible = false
	add_child(_overlay)
	_overlay.resized.connect(_fit)
	resized.connect(_lay_out)
	_lay_out()

	add_child(Backstage.new())
	var straight_in := Game.ui_shot != "" or Game.ui_panel != "" or Game.story_error != ""
	if _splashed or straight_in:
		_open(0.0 if here_before or straight_in else 0.7)
	else:
		_begin_splash()
	_splashed = true
	if Game.ui_panel == "stories" or Game.story_error != "":
		_show_stories()
	elif Game.ui_panel == "load":
		_show_load()
	elif Game.ui_panel == "options":
		_show_options()
	elif Game.ui_panel == "controls":
		_show_options()
		(_overlay.get_child(_overlay.get_child_count() - 1) as OptionsPanel).show_controls()


# --- Where things stand ----------------------------------------------------------------

# Everything is measured from the window's height, so the title keeps its proportions from a
# laptop to a television; on a narrow window it gives way to the width.
func _lay_out() -> void:
	var unit := minf(size.y, size.x * 0.72)
	var left := minf(size.x * 0.066, unit * 0.13)
	var words := maxi(roundi(unit * 0.036), 17)
	var chosen := get_viewport().gui_get_focus_owner()
	var chosen_text: String = chosen.text if chosen is Button and _menu.is_ancestor_of(chosen) else ""
	for c in _menu.get_children():
		_menu.remove_child(c)
		c.queue_free()
	_first = null
	var items := [["New Game", Game.go_to_new_game], ["Load Game", _show_load], ["Options", _show_options],
			["Quit", Game.quit_game]]
	if Stories.available():
		items.push_front(["Stories of the Aru", _show_stories])
	_menu.add_theme_constant_override("separation", roundi(unit * 0.0135))
	var again: Button = null
	for item in items:
		var b := OpeningLook.menu_item(item[0], item[1], words)
		_menu.add_child(b)
		if _first == null:
			_first = b
		if item[0] == chosen_text:
			again = b
	if again != null:
		again.grab_focus()
	_menu.reset_size()
	var home := _emblem_home(unit, left)
	_menu.position = Vector2(home.position.x + home.size.x * 0.055, home.end.y + unit * 0.052)
	_place_emblem()


func _emblem_home(unit: float, left: float) -> Rect2:
	var high := unit * 0.385
	return Rect2(Vector2(left * 0.82, unit * 0.062), Vector2(high * 1077.0 / 900.0, high))


func _place_emblem() -> void:
	var unit := minf(size.y, size.x * 0.72)
	var home := _emblem_home(unit, minf(size.x * 0.066, unit * 0.13))
	var high := unit * 0.56
	var middle := Rect2(size * 0.5 - Vector2(high * 1077.0 / 900.0, high) * 0.5, Vector2(high * 1077.0 / 900.0, high))
	var k := Primordial._ease(clampf(_dawn, 0.0, 1.0))
	if UiMotion.reduced():
		# No travel: it fades out in the middle and in again in its place.
		k = 0.0 if _dawn < 0.5 else 1.0
		_emblem.modulate.a = absf(_dawn - 0.5) * 2.0
	_emblem.position = middle.position.lerp(home.position, k)
	_emblem.size = middle.size.lerp(home.size, k)


# --- The splash --------------------------------------------------------------------------

func _begin_splash() -> void:
	_show_wait("Starting Societas")
	_splash = 0.0
	_dawn = 0.0
	_menu.modulate.a = 0.0
	_version.modulate.a = 0.0
	_shade.modulate.a = 0.0   # its tint would band on the black field, so it comes in with the light
	_menu.process_mode = Node.PROCESS_MODE_DISABLED
	_stage.exposure = 0.0
	_place_emblem()
	if UiMotion.reduced():
		_emblem.modulate.a = 0.0
	else:
		_emblem.prepare()
		_emblem.t = 0.0
	if Game.soundscape:
		Game.soundscape.opening("mark")


func _show_wait(phase: String) -> void:
	_preparing.text = phase + "…   On first launch the window may pause for a minute or two."
	_preparing.show()


# Straight to the menu, from black if the field was not there before it.
func _open(fade: float) -> void:
	_preparing.hide()
	_splash = -1.0
	_dawn = 1.0
	_emblem.t = Emblem.LENGTH
	_menu.process_mode = Node.PROCESS_MODE_INHERIT
	_place_emblem()
	if fade > 0.0:
		_stage.exposure = 0.0
	_light(1.0, fade)
	for c in [_menu, _version, _emblem, _shade]:
		if fade > 0.0 or c.modulate.a > 0.99:
			c.modulate.a = 0.0
		create_tween().tween_property(c, "modulate:a", 1.0, 0.45)
	if not _overlay.visible:
		_first.grab_focus()


func _process(delta: float) -> void:
	if _stage == null:
		return
	delta = minf(delta, 0.05)
	if _splash >= 0.0:
		_splash += delta
		var made := FADE_S if UiMotion.reduced() else Emblem.LENGTH
		if _splash < made:
			if UiMotion.reduced():
				_emblem.modulate.a = smoothstep(0.0, 1.0, _splash / FADE_S)
			else:
				_emblem.t = _splash
				_emblem.gleam = remap(_splash, Emblem.WHOLE_AT, Emblem.LENGTH, 0.0, 1.0)
			Backstage.wait = true
		elif _dawn <= 0.0 and (_stood < STAND_S or (not Backstage.done() and _stood < STAND_MOST_S)):
			# Draw the explanation before cold shader compilation can block a frame.
			_emblem.t = Emblem.LENGTH
			_emblem.gleam = -1.0
			_emblem.modulate.a = 1.0
			_show_wait(Backstage.phase())
			Backstage.wait = _stood == 0.0
			_stood += delta
		else:
			_preparing.hide()
			Backstage.wait = false
			if _dawn <= 0.0 and Game.soundscape:
				Game.soundscape.opening("dawn")
			_dawn = minf(_dawn + delta / DAWN_S, 1.0)
			_place_emblem()
			_stage.exposure = pow(smoothstep(0.0, 0.95, _dawn), 1.6)
			_menu.modulate.a = smoothstep(0.72, 1.0, _dawn)
			_version.modulate.a = _menu.modulate.a
			_shade.modulate.a = _menu.modulate.a
			if _dawn >= 1.0:
				_splash = -1.0
				_menu.process_mode = Node.PROCESS_MODE_INHERIT
				_first.grab_focus()
		return
	if UiMotion.reduced():
		_emblem.gleam = -1.0
		return
	_gleam += delta
	_emblem.gleam = fmod(_gleam, GLEAM_EVERY) / 2.6


func _end_splash() -> void:
	Backstage.wait = false
	if Game.soundscape and _dawn <= 0.0:
		Game.soundscape.opening("passed")
	_open(0.5)
	_emblem.modulate.a = 1.0


# Brings the field's light to `to` over some seconds.
func _light(to: float, seconds: float) -> void:
	if _lighting:
		_lighting.kill()
	if seconds <= 0.0:
		_stage.exposure = to
		return
	_lighting = create_tween()
	_lighting.tween_property(_stage, "exposure", to, seconds)


func _input(event: InputEvent) -> void:
	# Any key, button or click passes the splash, and does nothing else.
	if _splash >= 0.0 and event.is_pressed() and not event.is_echo() and not event is InputEventMouseMotion:
		get_viewport().set_input_as_handled()
		_end_splash()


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


func _fit() -> void:
	if _overlay.get_child_count() == 0 or not _overlay.get_child(-1) is Stories:
		_overlay.scale = Vector2.ONE
		return
	var k := minf(_overlay.size.x / 1200, _overlay.size.y / 780)
	_overlay.pivot_offset = _overlay.size * 0.5
	_overlay.scale = Vector2.ONE * clampf(k, 0.85, 1.6)


func _show_panel(panel: Control) -> void:
	for c in _overlay.get_children():
		c.queue_free()
	_overlay.add_child(panel)
	_fit()
	_overlay.visible = true
	_menu.visible = false
	_emblem.visible = false
	_shade.visible = false
	_light(0.26, 0.3)
	UiMotion.reveal(panel)


func _close_panel() -> void:
	_overlay.visible = false
	_emblem.visible = true
	_shade.visible = true
	_light(1.0, 0.4)
	for c in _overlay.get_children():
		c.queue_free()
	Game.story_slots(false)
	_menu.visible = true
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
