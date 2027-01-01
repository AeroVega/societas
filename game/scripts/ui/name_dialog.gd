# Naming the first tool users (sprint 5), shown when the journey through the
# ages ends: who they are, the circumstances the world handed them (the ones
# that name the player's own choices first), and a name for them. The name goes
# to the core (SimCore.name_species) and is saved with the planet. What the
# world itself is like for them, and the ages again, are there to be asked for.
# Towns and Cities: the same dialog renames what the world named (open_rename):
# a place, a region, a volcano or a fault, a Great Person (SimCore.rename).
# Sandbox and Chronicles: naming them is also where the player chooses how to
# go on (SimCore.choose_mode), once: first who they are and their name, then
# the two ways to play, side by side.
class_name NameDialog
extends Control

signal named(name: String)

var main: Node
var is_open := false
var _panel: PanelContainer
var _box: VBoxContainer
var _edit: LineEdit
var _on_rename := Callable()   # set while renaming: called with the new name
var _mode := 0                 # the mode picked on the cards (0: none yet)
var _ok: Button
var _foot: HBoxContainer
var _name := ""                # kept from the first step to the second
var _naming := false           # the name field is on show

const SANDBOX := 1
const CHRONICLES := 2
const MODES := {
	SANDBOX: ["Sandbox", "The world is yours to change", ["Everything is free, and nothing has to be earned", "Raise ranges, sink basins, and give or take what villages hold",
		"Live time runs at up to 1 year a second; jump decades whenever you like"]],
	CHRONICLES: ["Chronicles", "Follow peoples through their history", ["Mana pays for small changes to the land, Acumen for help to its people", "The game follows each change and shows whether it met its goal",
		"Time runs at up to a week a second; a change that holds earns 30 years"]],
}
# Simulation First: what the same two modes are while the management layer is off (main.gd, managing).
const WATCHED := {
	SANDBOX: ["Sandbox", "An experiment: change the conditions", ["The same world and the same peoples, going their own way", "Bring rain or drought, move a river, raise ranges, change what the land holds",
		"Compare it with the history that Chronicles tells"]],
	CHRONICLES: ["Chronicles", "Watch their history unfold", ["Go anywhere, from orbit down to a village street", "Follow peoples, places and events, and what each one grew from",
		"Let time run at up to a year a second, or let 10, 30 or 100 years pass at once"]],
}


func setup(main_node: Node) -> void:
	main = main_node
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	visible = false
	var center := CenterContainer.new()
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)
	# Sprint 12 (review F13): open, it takes every click; the interface behind
	# it waits for the name (it let clicks through to the HUD).
	mouse_filter = Control.MOUSE_FILTER_STOP
	_panel = PanelContainer.new()
	center.add_child(_panel)
	var parts := ShellTheme.dialog(_panel, 720)
	_box = parts[0]
	_foot = parts[1]


func _begin(heading: String) -> void:
	ShellTheme.empty(_box)
	ShellTheme.empty(_foot)
	_box.add_child(ShellTheme.label(heading, ShellTheme.TITLE, ShellTheme.GOLD_TITLE, ShellTheme.display()))
	_box.add_child(GildedOrnament.divider("arc"))
	_ok = null
	_naming = false


func _show() -> void:
	is_open = true
	visible = true
	UiMotion.reveal(_panel)


func open(kept_name := "") -> void:
	_on_rename = Callable()
	_mode = 0
	_name = kept_name
	_who()
	_show()


# First: who they are, how the player's world shaped them, and a name.
func _who() -> void:
	_begin("The first tool users")
	var state: Dictionary = main.state
	var sp: Dictionary = state.get("species", {})
	var ms: Array = state.get("eon", {}).get("milestones", [])
	if ms.size() >= 5:
		_box.add_child(ShellPage.para(Game.sentence(ms[4]["where"]) + "."))
	_box.add_child(_gap())
	_box.add_child(UiTheme.heading("How your world shaped them"))
	# The player's own choices first, then the rest, at most five lines.
	var circ: Array = sp.get("circumstances", []).duplicate()
	circ.sort_custom(func(a, b): return int(a.get("your_choice", false)) > int(b.get("your_choice", false)))
	for i in mini(circ.size(), 5):
		var c: Dictionary = circ[i]
		var good: bool = c.get("advantage", true)
		var words := VBoxContainer.new()
		words.add_theme_constant_override("separation", 0)
		words.add_child(ShellPage.fact(String(c["title"]) + (", by your choice" if c.get("your_choice", false) else ""), "Helps them" if good else "Tests them",
			ShellTheme.GAIN if good else ShellTheme.LOSS))
		words.add_child(ShellPage.small(String(c["text"])))
		_box.add_child(words)
	if not state.get("eon", {}).get("film", {}).get("dials", []).is_empty():
		var more := ShellTheme.button("The world they inherit", _inheritance, "QuietButton")
		more.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		_box.add_child(more)
	_box.add_child(_gap())
	_box.add_child(UiTheme.heading("What are they called?"))
	var current := String(sp.get("name", ""))
	_name_field(_name if _name != "" else (current if current != "" else suggest_name(int(state.get("seed", 1)))))
	if not state.get("eon", {}).get("chapters", []).is_empty():
		_foot.add_child(ShellTheme.button("See the ages again", _look_back, "QuietButton"))
	_ok = ShellTheme.button("Name them", _confirm, "PrimaryButton")
	_foot.add_child(_ok)


# The world they inherit, on a page of its own: the dials of Part One as the ages left them, each
# with the story behind it, and what is hardest in their land (state eon.film, from the survey of
# the land they came to).
func _inheritance() -> void:
	_name = _edit.text.strip_edges()
	_begin("The world they inherit")
	var film: Dictionary = main.state.get("eon", {}).get("film", {})
	for d in film.get("dials", []):
		_box.add_child(ShellPage.fact(String(d["name"]), dial_value_text(String(d["name"]), float(d["value"]))))
		_box.add_child(ShellPage.small(String(d["story"])))
	var beats: Array = film.get("beats", [])
	if not beats.is_empty():
		_box.add_child(_gap())
		_box.add_child(UiTheme.heading("What it asks of them"))
	for b in beats:
		_box.add_child(ShellPage.fact(String(b["title"]), Game.sentence(String(b["where"])), ShellTheme.LOSS))
		_box.add_child(ShellPage.small(String(b["cause"])))
	_ok = ShellTheme.button("Back", _who, "PrimaryButton")
	_foot.add_child(_ok)


static func dial_value_text(dial: String, value: float) -> String:
	match dial:
		"Time":
			return "%.2f billion years" % (value / 1e9)
		"The start":
			return "%d%% hard" % int(round(value * 100.0))
	return "%d%%" % int(round(value * 100.0))


# The ages once more, before they are named: the journey comes back here (main.gd meet_people).
func _look_back() -> void:
	_name = _edit.text.strip_edges()
	is_open = false
	visible = false
	main.journey.replay()


func _gap() -> Control:
	var c := Control.new()
	c.custom_minimum_size.y = 6
	return c


func _name_field(text: String) -> void:
	_edit = LineEdit.new()
	_edit.max_length = 40
	_edit.text = text
	_edit.select_all_on_focus = true
	_edit.text_submitted.connect(func(_t): _confirm())
	_box.add_child(_edit)
	_naming = true
	var field := _edit
	(func():
		if is_instance_valid(field) and field.is_inside_tree():
			field.grab_focus()).call_deferred()


# Then: which way to play. One choice, made once for this world.
func _how() -> void:
	_begin("How will you follow the %s?" % _name.trim_prefix("The ").trim_prefix("the "))
	_box.add_child(ShellPage.para("Both begin from this world as it stands, and its people answer in their own way in either."))
	_mode_cards()
	_box.add_child(ShellPage.small("You choose once. The save “The first tool users” keeps this moment, so you can come back and play it the other way."))
	_foot.add_child(ShellTheme.button("Back", _who))
	_ok = ShellTheme.button("Choose one to begin", _confirm, "PrimaryButton")
	_ok.disabled = true
	_ok.tooltip_text = "Select Sandbox or Chronicles above to enable this button."
	_foot.add_child(_ok)
	if not main.managing():   # watching is the way in; Sandbox stands beside it
		_pick_mode(CHRONICLES)


# The two ways side by side: what each is, and what is different in it.
func _mode_cards() -> void:
	_box.add_child(_gap())
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	var group := ButtonGroup.new()
	var modes: Dictionary = MODES if main.managing() else WATCHED
	for m in [SANDBOX, CHRONICLES] if main.managing() else [CHRONICLES, SANDBOX]:
		var words := VBoxContainer.new()
		words.add_theme_constant_override("separation", 8)
		words.add_child(ShellTheme.label(modes[m][0], ShellTheme.TITLE - 3, ShellTheme.GOLD_TITLE, ShellTheme.display()))
		words.add_child(ShellTheme.label(modes[m][1], ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.medium()))
		for line in modes[m][2]:
			words.add_child(ShellPage.small(line))
		var b := ShellTheme.row_button(words, func(): pass, "%s. %s" % [modes[m][0], modes[m][1]])
		b.name = "Mode%d" % m
		b.toggle_mode = true
		b.button_group = group
		b.size_flags_vertical = Control.SIZE_FILL
		b.toggled.connect(func(on: bool):
			if on:
				_pick_mode(m))
		row.add_child(b)
	_box.add_child(row)
	_box.add_child(_gap())


func _pick_mode(m: int) -> void:
	_mode = m
	var card := find_child("Mode%d" % m, true, false) as Button
	if card:
		card.set_pressed_no_signal(true)
	if _ok and not _naming:
		_ok.disabled = false
		_ok.tooltip_text = ""
		_ok.text = ("Play " if main.managing() else "Begin ") + String(MODES[m][0])


# Renames one thing: `what` says what it is ("Veikim, a city at a confluence"), `current` is its
# name now, and `done` takes the new one.
func open_rename(what: String, current: String, done: Callable) -> void:
	_on_rename = done
	_begin("Rename")
	_box.add_child(ShellPage.para(what))
	_name_field(current)
	_box.add_child(ShellPage.small("The new name is used from now on. The record keeps what was written before."))
	_foot.add_child(ShellTheme.button("Cancel", _close))
	_ok = ShellTheme.button("Rename", _confirm, "PrimaryButton")
	_foot.add_child(_ok)
	_show()


func _confirm() -> void:
	if _naming:
		_name = _edit.text.strip_edges()
		if _name == "":
			return
	if _on_rename.is_valid():
		var done := _on_rename
		_close()
		done.call(_name)
		return
	if _mode == 0:
		if _naming:
			_how()
		return
	# The moment before the choice, kept so the world can be played the other way too.
	main.save_emergence()
	main.sim.name_species(_name)
	main.sim.choose_mode(_mode)
	# Leave the evenly lit workbench at the first Chronicles handoff. Later
	# toggles, replays and ordinary loads keep the player's chosen lighting.
	if _mode == CHRONICLES:
		main.ui.day_night_enabled = true
	is_open = false
	UiMotion.conceal(_panel, Vector2(0.5, 0.5), true, func(): visible = false)
	named.emit(_name)


func _close() -> void:
	_on_rename = Callable()
	is_open = false
	UiMotion.conceal(_panel, Vector2(0.5, 0.5), true, func(): visible = false)


# The cancel key closes a rename (the species must be named), before the name field takes it.
func _input(event: InputEvent) -> void:
	if is_open and _on_rename.is_valid() and Controls.pressed(event, "cancel"):
		_close()
		get_viewport().set_input_as_handled()


# A name to start from, the same for the same planet.
static func suggest_name(seed: int) -> String:
	var first := ["Ka", "Tu", "Me", "Sa", "Ilo", "Va", "Ren", "Oru", "Za", "Ny"]
	var middle := ["ra", "lo", "ve", "mi", "tha", "nu", "ske", "di", "ya", "re"]
	var last := ["n", "ri", "th", "sh", "ki", "l", "vi", "m", "dra", "s"]
	var rng := RandomNumberGenerator.new()
	rng.seed = seed * 7919 + 17
	return first[rng.randi() % first.size()] + middle[rng.randi() % middle.size()] + last[rng.randi() % last.size()]
