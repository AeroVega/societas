# "Begin the age of life" (sprint 5): before the player commits, what is set from then on
# (SimCore.preview_commit) and what stays theirs to shape on the way to the first people. The way
# on leads to where those people will begin, chosen by the player or left to nature; then "Before
# the age of life" is saved and the ages begin (main.gd: begin_age_of_life).
class_name CommitPanel
extends Control

var main: Node
var is_open := false
var _box: VBoxContainer
var _foot: HBoxContainer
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
	var parts := ShellTheme.dialog(_panel, 660)
	_box = parts[0]
	_foot = parts[1]


func open() -> void:
	if is_open or main.in_ages():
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
	ShellTheme.empty(_box)
	ShellTheme.empty(_foot)
	_box.add_child(ShellTheme.label("Begin the age of life", ShellTheme.TITLE, ShellTheme.GOLD_TITLE, ShellTheme.display()))
	_box.add_child(GildedOrnament.divider("arc"))
	_box.add_child(ShellPage.para("Billions of years pass, and life takes hold of the world you made. You fly through them, and time stops at each great change: go on, or shape the land for what comes next."))
	var ready: bool = preview.get("ready", false)
	if not ready:
		_box.add_child(ShellPage.para("Not yet: " + String(preview.get("reason", "")), ShellTheme.LOSS))
	var survey: Dictionary = main.state.get("hardships", {})
	if not survey.is_empty():
		_box.add_child(ShellPage.small("Ease %d%%, steadiness %d%%, %.2f billion Earth years to come" % [
			roundi(survey["ease"] * 100.0), roundi(survey["steadiness"] * 100.0), float(survey["years"]) / 1e9]))
	var gap := Control.new()
	gap.custom_minimum_size.y = 8
	_box.add_child(gap)
	_box.add_child(UiTheme.heading("Set from now on"))
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 24)
	grid.add_theme_constant_override("v_separation", 5)
	for item in preview.get("locks", []):
		_lock(grid, String(item["name"]), String(item["value"]))
	# The start is part of the lock list: chosen at the next step, locked here.
	_lock(grid, "Where people begin", "Chosen next, or left to nature" if not preview.get("start_chosen", false) \
		else "The place you chose. You can choose again before you begin")
	_box.add_child(grid)
	var after := Control.new()
	after.custom_minimum_size.y = 8
	_box.add_child(after)
	_box.add_child(UiTheme.heading("Still yours at every stop"))
	_box.add_child(ShellPage.small("Land, rivers, coasts, soils and the weather of a region, until the first people come. What you change decides where life spreads and where they begin. You can also change nothing, or go straight to the first people."))
	_box.add_child(ShellPage.small("The save “Before the age of life” keeps this world as it is now, so you can come back and begin again."))
	_foot.add_child(ShellTheme.button("Keep building", func(): close()))
	var nature := ShellTheme.button("Leave it to nature", _confirm)
	nature.tooltip_text = "Not ready yet: finish stabilizing the planet's climate and liquid water first." if not ready else "The first people begin where the land suits them best."
	nature.disabled = not ready
	_foot.add_child(nature)
	_begin = ShellTheme.button("Choose where they begin", _choose_start, "PrimaryButton")
	_begin.tooltip_text = "Not ready yet: finish stabilizing the planet's climate and liquid water first." if not ready else "Pick where the first people begin on the globe."
	_begin.disabled = not ready
	_foot.add_child(_begin)


static func _lock(grid: Control, what: String, value: String) -> void:
	var k := ShellTheme.label(what, ShellTheme.BODY, ShellTheme.MUTED, null, false)
	k.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	grid.add_child(k)
	grid.add_child(ShellPage.para(value))


# The player's way on: close the lock list and open the start picker, which
# sends the choice and then the commit.
func _choose_start() -> void:
	if not preview.get("ready", false):
		return
	close(false)
	main.start_picker.open(preview.get("start_direction", Vector3.ZERO))


# On without a choice of place: the ages find the people's own.
func _confirm() -> void:
	if not preview.get("ready", false):
		return
	close(false)
	main.begin_age_of_life()
