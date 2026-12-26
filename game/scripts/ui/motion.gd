# Interface motion: the controls answer with motion, quietly. The planet
# carries the game's expression; the panel around it is an instrument, so
# its motion only says that an input registered and where a panel came from.
#
# - Buttons, option buttons and the chips ease their background, border and
#   text between rest, hover, pressed and on (about 110 ms), and dip a little
#   while held, so a press feels physical.
# - Sliders ease their filled track brighter while hovered or dragged.
# - Dropdown lists fade in and drop a few pixels from their button.
# - Panels and menus fade and settle from a slightly smaller scale when they
#   open (220 ms, decelerating) and leave faster (130 ms): reveal() and
#   conceal().
# - Reduce motion (Options) keeps the colour and fade feedback, shortened,
#   and drops every change of size or place.
#
# One node, added by the Game autoload, wires every control as it enters the
# tree, so no screen has to opt in. Easing is exponential smoothing per frame,
# which an interruption (hovering off mid-press) simply retargets.
class_name UiMotion
extends Node

const STATE_TIME := 0.11       # seconds to most of the way between control states
const PRESS_SCALE := 0.965
const OPEN_TIME := 0.22
const CLOSE_TIME := 0.13
const OPEN_SCALE := 0.97
const POPUP_DROP := 6.0
const POPUP_FONTS := ["font_color", "font_hover_color", "font_accelerator_color"]

var _buttons: Array = []   # [Button, live StyleBoxFlat, state styles, state font colours, scale, font colour shown, applied once]
var _sliders: Array = []   # [Slider, StyleBoxFlat live, Color rest, Color lit]
var _popups: Array = []    # [PopupMenu, float t, Vector2i rest position, StyleBoxFlat live, Color bg]


static var _live: UiMotion


func _ready() -> void:
	_live = self
	get_tree().node_added.connect(_on_node_added)


static func reduced() -> bool:
	return Game.settings.get("reduce_motion", false)


func _on_node_added(node: Node) -> void:
	# A node can leave the tree and come back (a menu panel swapped out and
	# in again): wire it once.
	if node.has_meta("ui_motion") or node.has_meta("ui_motion_pending"):
		return
	if node is Button:
		_when_ready(node, _wire_button.bind(node))
	elif node is Slider:
		_when_ready(node, _wire_slider.bind(node))
	elif node is PopupMenu:
		node.set_meta("ui_motion", true)
		node.about_to_popup.connect(_on_popup.bind(node))


func _when_ready(node: Node, wire: Callable) -> void:
	if node.is_node_ready():
		wire.call()
	else:
		node.set_meta("ui_motion_pending", true)
		node.ready.connect(func():
			node.remove_meta("ui_motion_pending")
			wire.call(), CONNECT_ONE_SHOT)


# --- Buttons --------------------------------------------------------------------

func _wire_button(b: Button) -> void:
	if not is_instance_valid(b) or b.has_meta("ui_motion"):
		return
	var states := {}
	for st in ["normal", "hover", "pressed", "disabled"]:
		var sb := b.get_theme_stylebox(st)
		if not sb is StyleBoxFlat:
			return  # not one of the theme's flat buttons: leave it be
		states[st] = sb
	var fonts := {
		"normal": b.get_theme_color("font_color"),
		"hover": b.get_theme_color("font_hover_color"),
		"pressed": b.get_theme_color("font_pressed_color"),
		"disabled": b.get_theme_color("font_disabled_color"),
	}
	var live: StyleBoxFlat = (states["normal"] as StyleBoxFlat).duplicate()
	b.begin_bulk_theme_override()
	for st in ["normal", "hover", "pressed", "hover_pressed", "disabled"]:
		b.add_theme_stylebox_override(st, live)
	b.end_bulk_theme_override()
	b.set_meta("ui_motion", true)
	var entry := [b, live, states, fonts, 1.0, fonts["normal"], false]
	_apply_button(entry, 1.0)
	_buttons.append(entry)


# A button given another look (a theme variation) after it was wired.
static func rewire(b: Button) -> void:
	for st in ["normal", "hover", "pressed", "hover_pressed", "disabled"]:
		b.remove_theme_stylebox_override(st)
	for f in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color", "font_focus_color"]:
		b.remove_theme_color_override(f)
	b.remove_meta("ui_motion")
	if is_instance_valid(_live):
		_live.rewire_button(b)


func rewire_button(b: Button) -> void:
	_buttons = _buttons.filter(func(e): return e[0] != b)
	_wire_button(b)


func _button_state(b: Button) -> String:
	if b.disabled:
		return "disabled"
	if b.button_pressed or (b.is_pressed() and b.toggle_mode):
		return "pressed"
	if b.is_hovered():
		return "hover"
	return "normal"


func _apply_button(entry: Array, k: float) -> void:
	var b: Button = entry[0]
	var live: StyleBoxFlat = entry[1]
	var state := _button_state(b)
	var target: StyleBoxFlat = entry[2][state]
	var bg := target.bg_color
	var border := target.border_color
	# Hovering a button that is on lightens it a touch, as hover does at rest.
	if state == "pressed" and b.is_hovered():
		bg = bg.lightened(0.08)
	# Only touch what still moves: a changed stylebox redraws, and a changed
	# colour override re-themes the button.
	if not _near(live.bg_color, bg) or not _near(live.border_color, border):
		live.bg_color = live.bg_color.lerp(bg, k) if k < 1.0 else bg
		live.border_color = live.border_color.lerp(border, k) if k < 1.0 else border
	var font: Color = entry[3][state]
	var now: Color = entry[5]
	if b.text != "" and (not _near(now, font) or not entry[6]):
		var col := now.lerp(font, k) if k < 1.0 and entry[6] else font
		if _near(col, font):
			col = font
		b.begin_bulk_theme_override()
		for f in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color", "font_focus_color"]:
			b.add_theme_color_override(f, col)
		b.end_bulk_theme_override()
		entry[5] = col
		entry[6] = true
	# A held press dips the button; it springs back on release.
	var want := PRESS_SCALE if (b.is_pressed() and b.is_hovered() and not b.disabled and not reduced()) else 1.0
	if absf(entry[4] - want) > 0.0005 or b.scale.x != entry[4]:
		var sk := clampf(k * 1.6, 0.0, 1.0)
		entry[4] = lerpf(entry[4], want, sk) if absf(entry[4] - want) > 0.0005 else want
		b.pivot_offset = b.size * 0.5
		b.scale = Vector2(entry[4], entry[4])


static func _near(a: Color, b: Color) -> bool:
	return absf(a.r - b.r) + absf(a.g - b.g) + absf(a.b - b.b) + absf(a.a - b.a) < 0.004


# --- Sliders --------------------------------------------------------------------

func _wire_slider(s: Slider) -> void:
	if not is_instance_valid(s) or s.has_meta("ui_motion"):
		return
	var rest := s.get_theme_stylebox("grabber_area")
	var lit := s.get_theme_stylebox("grabber_area_highlight")
	if not rest is StyleBoxFlat or not lit is StyleBoxFlat:
		return
	var live: StyleBoxFlat = (rest as StyleBoxFlat).duplicate()
	s.add_theme_stylebox_override("grabber_area", live)
	s.add_theme_stylebox_override("grabber_area_highlight", live)
	s.set_meta("ui_motion", true)
	_sliders.append([s, live, (rest as StyleBoxFlat).bg_color, (lit as StyleBoxFlat).bg_color])


# --- Dropdown lists -------------------------------------------------------------

func _on_popup(p: PopupMenu) -> void:
	# Wait a frame for the popup to take its place below its button.
	await get_tree().process_frame
	if not is_instance_valid(p) or not p.visible:
		return
	p.remove_theme_stylebox_override("panel")
	var panel := p.get_theme_stylebox("panel")
	var live: StyleBoxFlat = null
	var bg := Color.BLACK
	if panel is StyleBoxFlat:
		live = (panel as StyleBoxFlat).duplicate()
		bg = live.bg_color
		p.add_theme_stylebox_override("panel", live)
	for e in _popups:
		if e[0] == p:
			_popups.erase(e)
			break
	p.remove_theme_stylebox_override("hover")
	var hover := p.get_theme_stylebox("hover")
	var hover_live: StyleBoxFlat = null
	var hover_bg := Color.BLACK
	if hover is StyleBoxFlat:
		hover_live = (hover as StyleBoxFlat).duplicate()
		hover_bg = hover_live.bg_color
		p.add_theme_stylebox_override("hover", hover_live)
	# The list's own text colours, before any fade touched them.
	var fonts := {}
	for f in POPUP_FONTS:
		p.remove_theme_color_override(f)
		fonts[f] = p.get_theme_color(f)
	var rest := p.position
	if not reduced():
		p.position = rest - Vector2i(0, int(POPUP_DROP))
	_popups.append([p, 0.0, rest, live, bg, hover_live, hover_bg, fonts])
	_fade_popup(_popups[-1], 0.0)


func _process(delta: float) -> void:
	var t := STATE_TIME * (0.5 if reduced() else 1.0)
	var k := 1.0 - exp(-delta * 3.0 / t)
	var alive: Array = []
	for entry in _buttons:
		if is_instance_valid(entry[0]):
			if entry[0].is_visible_in_tree():
				_apply_button(entry, k)
			alive.append(entry)
	_buttons = alive
	alive = []
	for entry in _sliders:
		# Untyped until checked: a typed assignment of a freed slider is itself a script error.
		var freed = entry[0]
		if not is_instance_valid(freed):
			continue
		var s: Slider = freed
		alive.append(entry)
		if s.is_visible_in_tree():
			var hot := s.get_global_rect().has_point(s.get_global_mouse_position()) and s.editable
			var live: StyleBoxFlat = entry[1]
			var want: Color = entry[3] if hot else entry[2]
			if not _near(live.bg_color, want):
				live.bg_color = live.bg_color.lerp(want, k)
			elif live.bg_color != want:
				live.bg_color = want
	_sliders = alive
	alive = []
	for entry in _popups:
		var raw = entry[0]
		if not is_instance_valid(raw):
			continue
		var p: PopupMenu = raw
		if not p.visible:
			continue
		entry[1] = minf(1.0, entry[1] + delta / (0.09 if reduced() else 0.15))
		var e := 1.0 - pow(1.0 - entry[1], 3.0)
		var rest: Vector2i = entry[2]
		if not reduced():
			p.position = rest - Vector2i(0, int(round(POPUP_DROP * (1.0 - e))))
		_fade_popup(entry, entry[1])
		if entry[1] < 1.0:
			alive.append(entry)
		else:
			p.position = rest
			for f in POPUP_FONTS:
				p.remove_theme_color_override(f)
	_popups = alive


# The list's background is there at once, so the text behind it never shows
# through; the rows, the hovered row and the text fade in over it.
func _fade_popup(entry: Array, t: float) -> void:
	var p: PopupMenu = entry[0]
	var e := 1.0 - pow(1.0 - t, 3.0)
	if entry[5] != null:
		var hb: Color = entry[6]
		(entry[5] as StyleBoxFlat).bg_color = Color(hb, hb.a * e)
		(entry[5] as StyleBoxFlat).border_color = Color(UiTheme.ACCENT, 0.45 * e)
	for f in POPUP_FONTS:
		var c: Color = entry[7][f]
		p.add_theme_color_override(f, Color(c, c.a * e))


# --- Panels ---------------------------------------------------------------------

# Shows a panel: it fades in and settles from a slightly smaller scale about
# the pivot (a fraction of its size: 0.5, 0 grows from the top centre).
# With move false it only fades (a full-screen dimmer, say).
static func reveal(c: Control, pivot := Vector2(0.5, 0.5), move := true) -> void:
	_stop(c)
	c.visible = true
	c.modulate.a = 0.0
	var tw := c.create_tween().set_parallel().set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	var time := OPEN_TIME * (0.5 if reduced() else 1.0)
	tw.tween_property(c, "modulate:a", 1.0, time)
	c.set_meta("ui_motion_tween", tw)
	if move and not reduced():
		c.scale = Vector2(OPEN_SCALE, OPEN_SCALE)
		c.pivot_offset = c.size * pivot
		await c.get_tree().process_frame  # its size is known once laid out
		if not is_instance_valid(c) or c.get_meta("ui_motion_tween", null) != tw:
			return  # closed again, or reopened, meanwhile
		c.pivot_offset = c.size * pivot
		var grow := c.create_tween().set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
		grow.tween_property(c, "scale", Vector2.ONE, time)
		c.set_meta("ui_motion_grow", grow)


# Hides a panel: a quicker fade (and a slight shrink), then not visible.
static func conceal(c: Control, pivot := Vector2(0.5, 0.5), move := true, done := Callable()) -> void:
	if not c.visible or c.has_meta("ui_motion_closing"):
		return
	_stop(c)
	c.set_meta("ui_motion_closing", true)
	# Ease out: the exit starts moving on the input's own frame.
	var tw := c.create_tween().set_parallel().set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	var time := CLOSE_TIME * (0.6 if reduced() else 1.0)
	tw.tween_property(c, "modulate:a", 0.0, time)
	if move and not reduced():
		c.pivot_offset = c.size * pivot
		tw.tween_property(c, "scale", Vector2(OPEN_SCALE, OPEN_SCALE), time)
	tw.chain().tween_callback(func():
		c.visible = false
		c.modulate.a = 1.0
		c.scale = Vector2.ONE
		c.remove_meta("ui_motion_closing")
		if done.is_valid():
			done.call())
	c.set_meta("ui_motion_tween", tw)


# True while a panel shows and is not on its way out.
static func is_shown(c: Control) -> bool:
	return c.visible and not c.has_meta("ui_motion_closing")


# Shows or hides with motion.
static func show_if(c: Control, on: bool, pivot := Vector2(0.5, 0.5)) -> void:
	if on and not is_shown(c):
		reveal(c, pivot)
	elif not on and c.visible:
		conceal(c, pivot)


static func _stop(c: Control) -> void:
	if c.has_meta("ui_motion_tween"):
		var old: Tween = c.get_meta("ui_motion_tween")
		if old and old.is_valid():
			old.kill()
		c.remove_meta("ui_motion_tween")
	if c.has_meta("ui_motion_grow"):
		var grow: Tween = c.get_meta("ui_motion_grow")
		if grow and grow.is_valid():
			grow.kill()
		c.remove_meta("ui_motion_grow")
	if c.has_meta("ui_motion_closing"):
		c.remove_meta("ui_motion_closing")
	c.modulate.a = 1.0
	c.scale = Vector2.ONE
