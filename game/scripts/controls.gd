# Standard Controls: every key the game answers to is an action in Godot's
# InputMap, defined here once. Two layouts ship: Strategy (the default:
# mouse-led camera, arrow keys, panels on the F keys) and RTS (adds WASD and
# screen-edge panning). The player can rebind any action in Options; the
# Game autoload saves the bindings in user://settings.cfg and applies them
# here. The help overlay and the tool tips read the current bindings through
# key(), keys() and text(), so they never go stale.
#
# A binding is a string: "Ctrl+Shift+Z" (the key's label in the current
# layout), "phys:W" (the key at W's place on a US keyboard, for movement) or
# "Mouse 4" / "Mouse 5" (the side buttons).
class_name Controls
extends RefCounted

const PRESETS := ["strategy", "rts"]
const PRESET_NAMES := ["Strategy (mouse-led, the default)", "RTS (WASD moves the view)"]
const MAX_BINDINGS := 2  # a primary and a secondary key per action

# The tool slots. Before the age of life the first ten pick from the page of
# the toolbox that is open, in the order it lists them, and the second bank
# (Ctrl and a number) opens its pages. In the age of life each slot holds one
# power, the civilization-scale ones on the second bank.
const TOOL_BANK := 10
const TOOL_SLOTS := 20

# [id, group, label, Strategy keys, RTS keys (empty: as Strategy)]
const _BASE := [
	["camera_forward", "Camera", "Move the view forward", ["Up"], ["phys:W", "Up"]],
	["camera_back", "Camera", "Move the view back", ["Down"], ["phys:S", "Down"]],
	["camera_left", "Camera", "Move the view left", ["Left"], ["phys:A", "Left"]],
	["camera_right", "Camera", "Move the view right", ["Right"], ["phys:D", "Right"]],
	["camera_rotate_left", "Camera", "Turn the view left", ["phys:Q"], []],
	["camera_rotate_right", "Camera", "Turn the view right", ["phys:E"], []],
	["camera_tilt_up", "Camera", "Tilt: look down more steeply", ["Ctrl+Up"], []],
	["camera_tilt_down", "Camera", "Tilt: look toward the horizon", ["Ctrl+Down"], []],
	["zoom_in", "Camera", "Zoom in", ["PageUp"], []],
	["zoom_out", "Camera", "Zoom out", ["PageDown"], []],
	["focus_home", "Camera", "Back to the homeland (age of life)", ["Home"], []],
	["toggle_close_up", "Camera", "Out to see the whole planet, and back to the view you left (age of life)", ["G"], []],
	["arrive", "Camera", "Skip the rest of a flight", ["End"], []],
	["pause", "Time", "Pause or resume", ["Space"], []],
	["speed_up", "Time", "Faster", ["Equal", "Kp Add"], []],
	["speed_down", "Time", "Slower", ["Minus", "Kp Subtract"], []],
	["run_to_event", "Time", "Run to the next event (age of life)", ["F"], []],
]
const _TOOL_OPTIONS := [
	["tool_less", "Tools", "Tool option: smaller, shallower, or the wind left", ["BracketLeft"], []],
	["tool_more", "Tools", "Tool option: larger, deeper, or the wind right", ["BracketRight"], []],
	["tool_flip", "Tools", "Flip the tool: raise or lower, add or take away; the wind back", ["X"], []],
	["undo", "Tools", "Undo (before the age of life)", ["Ctrl+Z"], []],
	["redo", "Tools", "Redo (before the age of life)", ["Ctrl+Y", "Ctrl+Shift+Z"], []],
	["cancel", "Tools", "Put the tool down, close a panel, then the menu", ["Escape"], []],
	["toggle_water_preview", "Tools", "Water preview: where it drains, and what a path or area would do (before the age of life)", ["P"], []],
	["toggle_weather_preview", "Views and panels", "Climate and weather: what is normal, what is happening, and what your changes did", ["T"], []],
	["weather_view_next", "Views and panels", "Climate and weather: next view", ["Period"], []],
	["weather_view_prev", "Views and panels", "Climate and weather: previous view", ["Comma"], []],
	["apply_proposal", "Tools", "Make the change the water preview forecasts", ["Enter", "Kp Enter"], []],
]
const _VIEWS := [
	["map_view_next", "Views and panels", "Next map view", ["V"], []],
	["map_view_prev", "Views and panels", "Previous map view", ["Shift+V"], []],
	["toggle_map_projection", "Views and panels", "Switch thematic map between flat 2D map and 3D globe", ["C"], []],
]
const _PANELS := [
	["toggle_sun", "Views and panels", "Show or hide the sun", ["Shift+S"], []],
	["toggle_moon", "Views and panels", "Show or hide the moon", ["Shift+M"], []],
	["toggle_clouds", "Views and panels", "Show or hide the clouds", ["Shift+C"], []],
	["toggle_day_night", "Views and panels", "Day-night shading", ["N"], []],
	["help", "Views and panels", "Help: every control", ["F1", "H"], []],
	["record", "Views and panels", "The record (age of life)", ["F2", "Y"], []],
	["atlas", "Views and panels", "Historical Atlas: origins, migrations and lineages (age of life)", ["M"], []],
	["chronicles", "Views and panels", "The chronicles (age of life)", ["F3", "L"], []],
	["ledger", "Views and panels", "The ledger: peoples, places, trade, knowledge (age of life)", ["F8", "K"], []],
	["flame", "Views and panels", "Carry the flame (age of life)", ["F4", "B"], []],
	["toggle_minimaps", "Views and panels", "Map layers: what the map shows", ["F6"], []],
	["toggle_interface", "Views and panels", "Hide or restore the interface", ["F10"], []],
	["quicksave", "Game", "Quicksave", ["F5"], []],
	["quickload", "Game", "Quickload", ["F9"], []],
	["rename", "Game", "Rename what the pointer is on: a place, a volcano or fault, the land (age of life)", ["R"], []],
	["report_problem", "Game", "Report a problem: the picture, the view, the world and what just happened, in a folder", ["F11"], []],
	["copy_view", "Game", "Copy the view, as a line of text", ["Ctrl+F11"], []],
	["developer_mode", "Game", "Developer mode: the playtest panel", ["F7"], []],
]

# The mouse, which is not rebound: listed in the help and on the Controls page.
const GRAB_GESTURE := "Hold the right mouse button and drag"
const ZOOM_GESTURE := "Wheel"
const MOUSE := [
	["Left-click or drag", "Use the selected action."],
	["Right-drag", GRAB_GESTURE + " to move the ground, even with a tool selected."],
	["Middle-drag", "Turn and tilt the view."],
	[ZOOM_GESTURE, "Zoom. With a tool: Shift-wheel sizes it, Ctrl-wheel sets its strength (or how deep the land tool cuts)."],
	["Click", "Select and inspect. Double-click centres the view there."],
	["Right-click", "Put the tool down"],
	["Shift-click", "Sample a height with Flatten, or cast weather immediately"],
]

static var _actions: Array = []
static var _tips: Array = []  # [weakref, template, property]


# Every action, in the order the help and the Controls page list them.
static func actions() -> Array:
	if _actions.is_empty():
		_actions.append_array(_BASE)
		for i in TOOL_SLOTS:
			var k := ("Ctrl+" if i >= TOOL_BANK else "") + str((i % TOOL_BANK + 1) % 10)
			_actions.append(["tool_%d" % (i + 1), "Tools", "Tool slot %s" % k, [k], []])
		_actions.append_array(_TOOL_OPTIONS)
		_actions.append_array(_VIEWS)
		for i in Globe.OVERLAYS.size():
			_actions.append(["map_view_%d" % (i + 1), "Views and panels", "Map view: " + Globe.OVERLAYS[i], ["Shift+%d" % ((i + 1) % 10)], []])
		for i in Globe.SOCIETY_VIEWS.size():
			_actions.append(["society_view_%d" % (i + 1), "Views and panels", "Society view: " + Globe.SOCIETY_VIEWS[i] + " (age of life)", ["Alt+%d" % ((i + 1) % 10)], []])
		_actions.append_array(_PANELS)
	return _actions


static func ids() -> Array:
	return actions().map(func(a): return a[0])


static func label(id: String) -> String:
	for a in actions():
		if a[0] == id:
			return a[2]
	return id


static func defaults(preset := "strategy") -> Dictionary:
	var out := {}
	for a in actions():
		var keys: Array = a[3] if preset != "rts" or (a[4] as Array).is_empty() else a[4]
		out[a[0]] = keys.duplicate()
	return out


# Bindings read from a file: known actions only, each binding parsed and
# re-spelled, at most MAX_BINDINGS each; anything missing takes the preset's.
static func clean(saved: Dictionary, preset: String) -> Dictionary:
	var out := defaults(preset)
	for id in out:
		if not saved.has(id) or not (saved[id] is Array or saved[id] is PackedStringArray):
			continue
		var list: Array = []
		for s in saved[id]:
			var e := parse(str(s))
			if e != null and list.size() < MAX_BINDINGS:
				list.append(spell(e))
		out[id] = list
	return out


# Puts the bindings into the InputMap.
static func apply(bindings: Dictionary) -> void:
	for id in ids():
		if not InputMap.has_action(id):
			InputMap.add_action(id, 0.2)
		InputMap.action_erase_events(id)
		for s in bindings.get(id, []):
			var e := parse(str(s))
			if e != null:
				InputMap.action_add_event(id, e)
	refresh()


# --- Bindings as text ------------------------------------------------------------

static func parse(s: String) -> InputEvent:
	s = s.strip_edges()
	if s.begins_with("Mouse "):
		var n := int(s.trim_prefix("Mouse "))
		if n != 4 and n != 5:
			return null
		var mb := InputEventMouseButton.new()
		mb.button_index = MOUSE_BUTTON_XBUTTON1 if n == 4 else MOUSE_BUTTON_XBUTTON2
		return mb
	var physical := s.begins_with("phys:")
	if physical:
		s = s.trim_prefix("phys:")
	var parts := s.split("+")
	var e := InputEventKey.new()
	for i in parts.size() - 1:
		match parts[i]:
			"Ctrl": e.ctrl_pressed = true
			"Shift": e.shift_pressed = true
			"Alt": e.alt_pressed = true
			_: return null
	var code := OS.find_keycode_from_string(parts[parts.size() - 1])
	if code == KEY_NONE or code == KEY_UNKNOWN or _is_modifier(code):
		return null
	if physical:
		e.physical_keycode = code
	else:
		e.keycode = code
	return e


# A pressed key or side button as a binding string ("" if it can't be one).
static func spell(e: InputEvent) -> String:
	if e is InputEventMouseButton:
		var b := (e as InputEventMouseButton).button_index
		return "Mouse 4" if b == MOUSE_BUTTON_XBUTTON1 else ("Mouse 5" if b == MOUSE_BUTTON_XBUTTON2 else "")
	if not e is InputEventKey:
		return ""
	var k := e as InputEventKey
	var physical := k.keycode == KEY_NONE and k.physical_keycode != KEY_NONE
	var code := k.physical_keycode if physical else k.keycode
	if code == KEY_NONE or _is_modifier(code):
		return ""
	var mods := ""
	if k.ctrl_pressed:
		mods += "Ctrl+"
	if k.shift_pressed:
		mods += "Shift+"
	if k.alt_pressed:
		mods += "Alt+"
	return ("phys:" if physical else "") + mods + OS.get_keycode_string(code)


static func _is_modifier(code: Key) -> bool:
	return code in [KEY_SHIFT, KEY_CTRL, KEY_ALT, KEY_META, KEY_CAPSLOCK]


const _NICE := {"Equal": "=", "Minus": "−", "BracketLeft": "[", "BracketRight": "]", "Kp Add": "Keypad +",
	"Kp Subtract": "Keypad −", "Escape": "Esc", "PageUp": "Page Up", "PageDown": "Page Down", "Comma": ",",
	"Period": ".", "Slash": "/", "Semicolon": ";", "Apostrophe": "'", "QuoteLeft": "`", "BackSlash": "\\"}


# A binding as the player reads it: "Ctrl+Z", "W" (in their layout), "Page Up".
static func describe(s: String) -> String:
	if s.begins_with("Mouse "):
		return s
	var e := parse(s)
	if e == null:
		return s
	var k := e as InputEventKey
	var code := k.keycode
	if code == KEY_NONE:
		code = _layout_key(k.physical_keycode)
	var name := OS.get_keycode_string(code)
	var mods := ""
	if k.ctrl_pressed:
		mods += "Ctrl+"
	if k.shift_pressed:
		mods += "Shift+"
	if k.alt_pressed:
		mods += "Alt+"
	return mods + String(_NICE.get(name, name))


# The key at a physical place in the player's keyboard layout (headless
# runs have no layout: the US key).
static func _layout_key(physical: Key) -> Key:
	if DisplayServer.get_name() == "headless":
		return physical
	var code := DisplayServer.keyboard_get_keycode_from_physical(physical)
	return code if code != KEY_NONE else physical


static func bindings_of(id: String) -> Array:
	return Game.controls().get(id, [])


# The action's first key, as the player reads it ("" when unbound).
static func key(id: String) -> String:
	var list := bindings_of(id)
	return describe(str(list[0])) if not list.is_empty() else ""


# Every key of the action: "F2 or Y".
static func keys(id: String) -> String:
	return " or ".join(bindings_of(id).map(func(s): return describe(str(s))))


static var _placeholder := RegEx.create_from_string("\\{([a-z0-9_]+)\\}")


# Fills {action} with its key: "Help ({help})" -> "Help (F1)"; an unbound
# action reads "no key".
static func text(template: String) -> String:
	var out := template
	for m in _placeholder.search_all(template):
		var k := key(m.get_string(1))
		out = out.replace(m.get_string(), k if k != "" else "no key")
	return out


# A control whose tooltip (or text) names keys: set now and again whenever
# the bindings change.
static func tip(node: Control, template: String) -> Control:
	return _remember(node, template, "tooltip_text")


static func caption(node: Control, template: String) -> Control:
	return _remember(node, template, "text")


static func _remember(node: Control, template: String, property: String) -> Control:
	var kept: Array = []
	var found := false
	for t in _tips:
		var ref = t[0].get_ref()
		if ref == null or not is_instance_valid(ref):
			continue
		if ref == node and t[2] == property:
			t[1] = template
			found = true
		kept.append(t)
	if not found:
		kept.append([weakref(node), template, property])
	_tips = kept
	node.set(property, text(template))
	return node


static func refresh() -> void:
	var kept: Array = []
	for t in _tips:
		var node = t[0].get_ref()
		if node != null and is_instance_valid(node):
			node.set(t[2], text(t[1]))
			kept.append(t)
	_tips = kept


# --- Matching events ---------------------------------------------------------------

# The action a key, side button or scripted action event stands for: an exact
# match first (Shift+1 is a map view, not tool 1), then one that ignores extra
# modifiers (Shift and = still speed time up where + needs Shift).
static func matched(event: InputEvent) -> String:
	if event is InputEventAction:
		var a := (event as InputEventAction).action
		return String(a) if InputMap.has_action(a) else ""
	if not (event is InputEventKey or event is InputEventMouseButton):
		return ""
	for exact in [true, false]:
		for id in ids():
			if InputMap.has_action(id) and InputMap.event_is_action(event, id, exact):
				return id
	return ""


# A fresh press (not a release or a held key's repeat) of this action.
static func pressed(event: InputEvent, id: String) -> bool:
	return event.is_pressed() and not event.is_echo() and matched(event) == id


# Bindings that two actions share: [binding, first action, second action].
static func conflicts(bindings: Dictionary) -> Array:
	var seen := {}
	var out: Array = []
	for id in ids():
		for s in bindings.get(id, []):
			var k := _identity(str(s))
			if seen.has(k) and seen[k] != id:
				out.append([str(s), seen[k], id])
			else:
				seen[k] = id
	return out


# Two spellings of one key are the same binding: "phys:W" and "W" on a US keyboard.
static func _identity(s: String) -> String:
	var e := parse(s)
	if e is InputEventKey and (e as InputEventKey).keycode == KEY_NONE:
		var k := e as InputEventKey
		k.keycode = _layout_key(k.physical_keycode)
		k.physical_keycode = KEY_NONE
		return spell(k)
	return s if e == null else spell(e)


# Binds a key to an action, taking it from any other action that had it.
# Returns the actions it was taken from.
static func bind(bindings: Dictionary, id: String, index: int, binding: String) -> Array:
	var taken: Array = []
	var k := _identity(binding)
	for other in bindings:
		var list: Array = bindings[other]
		for i in range(list.size() - 1, -1, -1):
			if _identity(str(list[i])) == k and not (other == id and i == index):
				list.remove_at(i)
				if other != id:
					taken.append(other)
	var mine: Array = bindings.get(id, [])
	if index < mine.size():
		mine[index] = binding
	else:
		mine.append(binding)
	bindings[id] = mine.slice(0, MAX_BINDINGS)
	return taken
