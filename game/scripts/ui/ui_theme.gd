# The ground every screen's look is built on: dark graphite panels with
# hairline borders, light grey text and one amber accent for what is chosen
# and what to do next. ShellTheme adds the typefaces, the sizes and the kinds
# of button; the Game autoload shares the finished theme with every screen.
class_name UiTheme
extends RefCounted

const FONT_SIZE := 17
const BG := Color(0.035, 0.04, 0.05)            # behind the menus
const PANEL := Color(0.075, 0.085, 0.105, 0.92)
const PANEL_SOLID := Color(0.075, 0.085, 0.105)
const LINE := Color(1, 1, 1, 0.08)              # hairline borders
const TEXT := Color(0.90, 0.91, 0.93)
const MUTED := Color(0.62, 0.66, 0.72)
const ACCENT := Color(0.96, 0.76, 0.42)          # what is chosen, what to do next
const VALUE := Color(0.75, 0.85, 1.0)           # live numbers
const WARN := Color(1.0, 0.62, 0.2)
const DIFFICULTY := {
	"gentle": Color(0.55, 0.80, 0.60),
	"moderate": Color(0.95, 0.78, 0.45),
	"hard": Color(0.95, 0.50, 0.42),
}


static func _box(bg: Color, border: Color, radius := 6, margin := 8) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = bg
	s.border_color = border
	s.set_border_width_all(1)
	s.set_corner_radius_all(radius)
	s.set_content_margin_all(margin)
	return s


static func build() -> Theme:
	var t := Theme.new()
	t.default_font_size = FONT_SIZE
	t.set_stylebox("panel", "PanelContainer", _box(PANEL, LINE, 8, 12))
	t.set_stylebox("panel", "Panel", _box(PANEL_SOLID, LINE, 8, 12))
	for c in ["Label", "CheckBox", "CheckButton"]:
		t.set_color("font_color", c, TEXT)
	# Buttons: flat with a hairline; the accent marks hover, focus and "on".
	var normal := _box(Color(1, 1, 1, 0.04), LINE, 5, 6)
	normal.content_margin_left = 12
	normal.content_margin_right = 12
	var hover := normal.duplicate()
	hover.bg_color = Color(1, 1, 1, 0.09)
	var pressed := normal.duplicate()
	pressed.bg_color = Color(ACCENT, 0.16)
	pressed.border_color = Color(ACCENT, 0.7)
	var disabled := normal.duplicate()
	disabled.bg_color = Color(1, 1, 1, 0.015)
	var focus := _box(Color(0, 0, 0, 0), Color(ACCENT, 0.6), 5, 6)
	focus.draw_center = false
	for c in ["Button", "OptionButton", "MenuButton"]:
		t.set_stylebox("normal", c, normal)
		t.set_stylebox("hover", c, hover)
		t.set_stylebox("pressed", c, pressed)
		t.set_stylebox("hover_pressed", c, pressed)
		t.set_stylebox("disabled", c, disabled)
		t.set_stylebox("focus", c, focus)
		t.set_color("font_color", c, TEXT)
		t.set_color("font_hover_color", c, Color.WHITE)
		t.set_color("font_pressed_color", c, ACCENT)
		t.set_color("font_hover_pressed_color", c, ACCENT)
		t.set_color("font_disabled_color", c, Color(TEXT, 0.35))
	var field := _box(Color(0, 0, 0, 0.35), LINE, 4, 6)
	t.set_stylebox("normal", "LineEdit", field)
	t.set_stylebox("focus", "LineEdit", _box(Color(0, 0, 0, 0.35), Color(ACCENT, 0.6), 4, 6))
	t.set_color("font_color", "LineEdit", TEXT)
	t.set_stylebox("panel", "PopupMenu", _box(PANEL_SOLID, LINE, 4, 6))
	# The row under the pointer in a dropdown list, in the accent like a selection.
	t.set_stylebox("hover", "PopupMenu", _box(Color(ACCENT, 0.16), Color(ACCENT, 0.45), 3, 4))
	t.set_color("font_color", "PopupMenu", TEXT)
	t.set_color("font_hover_color", "PopupMenu", Color.WHITE)
	t.set_stylebox("panel", "TooltipPanel", _box(PANEL_SOLID, LINE, 4, 6))
	t.set_stylebox("panel", "ItemList", _box(Color(0, 0, 0, 0.3), LINE, 4, 4))
	t.set_stylebox("selected", "ItemList", _box(Color(ACCENT, 0.16), Color(ACCENT, 0.5), 3, 4))
	t.set_stylebox("selected_focus", "ItemList", _box(Color(ACCENT, 0.2), Color(ACCENT, 0.7), 3, 4))
	t.set_color("font_color", "ItemList", TEXT)
	t.set_color("font_selected_color", "ItemList", Color.WHITE)
	t.set_stylebox("slider", "HSlider", _box(Color(1, 1, 1, 0.10), Color(0, 0, 0, 0), 2, 2))
	t.set_stylebox("grabber_area", "HSlider", _box(Color(ACCENT, 0.45), Color(0, 0, 0, 0), 2, 2))
	t.set_stylebox("grabber_area_highlight", "HSlider", _box(Color(ACCENT, 0.65), Color(0, 0, 0, 0), 2, 2))
	t.set_stylebox("background", "ProgressBar", _box(Color(1, 1, 1, 0.08), Color(0, 0, 0, 0), 3, 0))
	t.set_stylebox("fill", "ProgressBar", _box(Color(ACCENT, 0.75), Color(0, 0, 0, 0), 3, 0))
	return t


# A heading: the text's own colour, with weight.
static func heading(text: String, size := FONT_SIZE + 1) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_font_override("font", ShellTheme.bold())
	return l


# Small grey explanatory text that wraps.
static func note(text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_font_size_override("font_size", FONT_SIZE - 2)
	l.add_theme_color_override("font_color", MUTED)
	return l


static func button(text: String, callback: Callable, toggle := false) -> Button:
	var b := Button.new()
	b.text = text
	b.toggle_mode = toggle
	b.pressed.connect(callback)
	ShellTheme.let_go(b)
	return b
