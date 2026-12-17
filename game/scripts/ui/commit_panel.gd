# "Begin the age of life" (sprint 5): before the player commits, the complete
# list of what will lock and the conditions their world hands the story, both
# from the core (SimCore.preview_commit). Confirming saves "Before the age of
# life" and sends the commit (main.gd: begin_age_of_life).
class_name CommitPanel
extends Control

var main: Node
var is_open := false
var _box: VBoxContainer
var _panel: PanelContainer
var _begin: Button
var preview: Dictionary = {}
var _was_paused := false


func setup(main_node: Node) -> void:
	main = main_node
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	visible = false
	var dim := ColorRect.new()
	dim.color = Color(0, 0, 0, 0.6)
	dim.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(dim)
	var center := CenterContainer.new()
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(center)
	_panel = PanelContainer.new()
	center.add_child(_panel)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.custom_minimum_size = Vector2(720, 640)
	_panel.add_child(scroll)
	_box = VBoxContainer.new()
	_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_box.add_theme_constant_override("separation", 8)
	scroll.add_child(_box)


func open() -> void:
	if is_open:
		return
	preview = main.sim.preview_commit()
	_fill()
	is_open = true
	_was_paused = main.state.get("paused", false)
	main.set_paused(true)
	UiMotion.reveal(self, Vector2(0.5, 0.5), false)
	UiMotion.reveal(_panel)


# Keep building: time runs again if it ran before the dialog opened.
func close(restore_pause := true) -> void:
	if not is_open:
		return
	is_open = false
	if restore_pause:
		main.set_paused(_was_paused)
	UiMotion.conceal(self, Vector2(0.5, 0.5), false)


func _fill() -> void:
	for c in _box.get_children():
		c.queue_free()
	_box.add_child(UiTheme.heading("Begin the age of life", UiTheme.FONT_SIZE + 10))
	var survey: Dictionary = main.state.get("hardships", {})
	if not survey.is_empty():
		_box.add_child(UiTheme.note("Ease %d%%      Steadiness %d%%      Time %.2f billion Earth years" % [
			roundi(survey["ease"] * 100.0), roundi(survey["steadiness"] * 100.0), float(survey["years"]) / 1e9]))
	_box.add_child(UiTheme.heading("These lock for good"))
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 18)
	grid.add_theme_constant_override("v_separation", 4)
	for item in preview.get("locks", []):
		var k := Label.new()
		k.text = item["name"]
		k.add_theme_color_override("font_color", UiTheme.ACCENT)
		grid.add_child(k)
		var v := Label.new()
		v.text = item["value"]
		v.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		v.custom_minimum_size = Vector2(470, 0)
		grid.add_child(v)
	# The start is part of the lock list: chosen at the next step, locked here.
	var start_key := Label.new()
	start_key.text = "Where the story begins"
	start_key.add_theme_color_override("font_color", UiTheme.ACCENT)
	grid.add_child(start_key)
	var start_value := Label.new()
	start_value.text = "The first people's place, which you choose next and never again" if not preview.get("start_chosen", false) \
		else "The place you chose (you can choose again before you begin)"
	start_value.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	start_value.custom_minimum_size = Vector2(470, 0)
	grid.add_child(start_value)
	_box.add_child(grid)
	_box.add_child(UiTheme.note("The land and planet settings lock here. During Life ashore, you can shelter one wild lineage near the first camps. If a shallow crossing and suitable habitat exist, you can help a herd cross during an ice age. You may also change how far a wild herd can migrate. Skip to leave nature alone. Once people arrive, local powers cost mana."))
	var ready: bool = preview.get("ready", false)
	if not ready:
		var why := Label.new()
		why.text = "Not yet: " + String(preview.get("reason", ""))
		why.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		why.add_theme_color_override("font_color", UiTheme.WARN)
		_box.add_child(why)
	_box.add_child(UiTheme.note("A save named \"Before the age of life\" will keep this world as it is now. Load it (or use the menu) to come back and begin again."))
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_theme_constant_override("separation", 10)
	row.add_child(UiTheme.button("Keep building", func(): close()))
	_begin = UiTheme.button("Choose where they begin", _choose_start)
	_begin.disabled = not ready
	row.add_child(_begin)
	for b in row.get_children():
		(b as Button).custom_minimum_size = Vector2(0, 38)
	_box.add_child(row)


# The player's way on: close the lock list and open the start picker, which
# sends the choice and then the commit.
func _choose_start() -> void:
	if not preview.get("ready", false):
		return
	close(false)
	main.start_picker.open(preview.get("start_direction", Vector3.ZERO))


# The commit with the eons' own pick (scripted runs, tests and captures).
func _confirm() -> void:
	if not preview.get("ready", false):
		return
	close(false)
	main.begin_age_of_life()
