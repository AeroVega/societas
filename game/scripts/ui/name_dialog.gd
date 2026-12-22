# Naming the first tool users (sprint 5), shown when the eon film ends: who
# they are, the circumstances the world handed them (the ones that name the
# player's own choices first), and a name for them. The name goes to the core
# (SimCore.name_species) and is saved with the planet.
# Towns and Cities: the same dialog renames what the world named (open_rename):
# a place, a region, a volcano or a fault, a Great Person (SimCore.rename).
# Sandbox and Chronicles: naming them is also where the player chooses how to
# go on (SimCore.choose_mode), once: first who they are and their name, then
# the two ways to play, side by side. A game saved before the modes is offered
# the same choice (open_mode_choice).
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
var _mode_only := false        # choosing a mode for a game saved before the modes
var _ok: Button
var _foot: HBoxContainer
var _name := ""                # kept from the first step to the second
var _naming := false           # the name field is on show

const SANDBOX := 1
const CHRONICLES := 2
const CLASSIC := 3
const MODES := {
	SANDBOX: ["Sandbox", "The world is yours to change", ["Everything is free, and nothing has to be earned", "Raise ranges, sink basins, and give or take what villages hold",
		"Time runs as fast as 30 years a second"]],
	CHRONICLES: ["Chronicles", "Follow peoples through their history", ["Mana pays for small changes to the land, Acumen for help to its people", "The game follows each change and shows whether it held",
		"Time runs at up to a year a second; a change that holds earns 30 years"]],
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
	var parts := ShellTheme.dialog(_panel, 660)
	_box = parts[0]
	_foot = parts[1]


func _begin(heading: String) -> void:
	ShellTheme.empty(_box)
	ShellTheme.empty(_foot)
	_box.add_child(ShellTheme.label(heading, ShellTheme.TITLE, ShellTheme.TEXT, ShellTheme.bold()))
	_ok = null
	_naming = false


func _show() -> void:
	is_open = true
	visible = true
	UiMotion.reveal(_panel)


func open() -> void:
	_on_rename = Callable()
	_mode = 0
	_mode_only = false
	_name = ""
	_who()
	_show()


# First: who they are, how the player's world shaped them, and a name.
func _who() -> void:
	_begin("The first tool users")
	var state: Dictionary = main.state
	var sp: Dictionary = state.get("species", {})
	var ms: Array = state.get("eon", {}).get("milestones", [])
	if ms.size() >= 5:
		_box.add_child(ShellPage.para(EonFilm._sentence(ms[4]["where"]) + "."))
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
	_box.add_child(_gap())
	_box.add_child(UiTheme.heading("What are they called?"))
	var current := String(sp.get("name", ""))
	_name_field(_name if _name != "" else (current if current != "" else suggest_name(int(state.get("seed", 1)))))
	_ok = ShellTheme.button("Name them", _confirm, "PrimaryButton")
	_foot.add_child(_ok)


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
	_foot.add_child(_ok)


# A game saved before Sandbox and Chronicles keeps its old rules until the player chooses.
func open_mode_choice() -> void:
	_on_rename = Callable()
	_mode = 0
	_mode_only = true
	_begin("Choose how to go on")
	_box.add_child(ShellPage.para("This game was saved before Sandbox and Chronicles. Until you choose, it keeps the rules it was made under."))
	_box.add_child(ShellPage.small("Its history, Mana and Acumen stay as they are whichever you pick."))
	_mode_cards()
	if main.state.get("society", {}).get("classic_kept", false):
		_foot.add_child(ShellTheme.button("Not now", _close))
	else:
		# Kept with the game: loading it again doesn't ask. The bar still offers the choice.
		var keep := ShellTheme.button("Keep the old rules", func():
			main.sim.choose_mode(CLASSIC)
			_close())
		keep.tooltip_text = "This game won't ask again when you load it. Choose a mode, in the bar at the top, offers it later."
		_foot.add_child(keep)
	_ok = ShellTheme.button("Choose one to go on", _confirm, "PrimaryButton")
	_ok.disabled = true
	_foot.add_child(_ok)
	_show()


# The two ways side by side: what each is, and what is different in it.
func _mode_cards() -> void:
	_box.add_child(_gap())
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	var group := ButtonGroup.new()
	for m in [SANDBOX, CHRONICLES]:
		var words := VBoxContainer.new()
		words.add_theme_constant_override("separation", 8)
		words.add_child(ShellTheme.label(MODES[m][0], ShellTheme.TITLE - 3, ShellTheme.TEXT, ShellTheme.bold()))
		words.add_child(ShellTheme.label(MODES[m][1], ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.medium()))
		for line in MODES[m][2]:
			words.add_child(ShellPage.small(line))
		var b := ShellTheme.row_button(words, func(): pass, "%s. %s" % [MODES[m][0], MODES[m][1]])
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
		_ok.text = "Play " + String(MODES[m][0])


# Renames one thing: `what` says what it is ("Veikim, a city at a confluence"), `current` is its
# name now, and `done` takes the new one.
func open_rename(what: String, current: String, done: Callable) -> void:
	_on_rename = done
	_mode_only = false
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
	if _mode_only:
		main.sim.choose_mode(_mode)
		_close()
		return
	# The moment before the choice, kept so the world can be played the other way too.
	main.save_emergence()
	main.sim.name_species(_name)
	main.sim.choose_mode(_mode)
	is_open = false
	UiMotion.conceal(_panel, Vector2(0.5, 0.5), true, func(): visible = false)
	named.emit(_name)


func _close() -> void:
	_on_rename = Callable()
	_mode_only = false
	is_open = false
	UiMotion.conceal(_panel, Vector2(0.5, 0.5), true, func(): visible = false)


# The cancel key closes a rename (the species must be named), before the name field takes it.
func _input(event: InputEvent) -> void:
	if is_open and (_on_rename.is_valid() or _mode_only) and Controls.pressed(event, "cancel"):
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
