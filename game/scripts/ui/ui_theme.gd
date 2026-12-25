# The ground every screen's look is built on: deep warm charcoal and obsidian
# panels with burnished gold-leaf borders, warm ivory text, and gold accents
# inspired by the Societas emblem. ShellTheme adds the serif heading and
# sans-serif data typefaces, sizes and button variations; the Game autoload
# shares the finished theme with every screen.
class_name UiTheme
extends RefCounted

const FONT_SIZE := 18
const BG := Color(0.032, 0.026, 0.021)                # deep warm obsidian behind menus
const PANEL := Color(0.060, 0.049, 0.040, 0.955)      # smoked charcoal panel ground
const PANEL_SOLID := Color(0.060, 0.049, 0.040)
const LINE := Color(0.86, 0.69, 0.36, 0.28)           # antique gold hairline borders
const LINE_STRONG := Color(0.95, 0.77, 0.40, 0.54)
const LINE_FAINT := Color(0.86, 0.69, 0.36, 0.15)
const TEXT := Color(0.96, 0.92, 0.83)                 # warm ivory ink
const MUTED := Color(0.76, 0.69, 0.57)                # warm parchment-taupe
const ACCENT := Color(0.95, 0.76, 0.39)               # burnished gold leaf
const GOLD_BRIGHT := Color(1.00, 0.90, 0.62)          # specular gold leaf glint
const GOLD_DEEP := Color(0.62, 0.46, 0.19)            # antique bronze shadow
const VALUE := Color(0.95, 0.86, 0.62)                # sunlit champagne live numbers
const WARN := Color(0.98, 0.62, 0.26)
const DIFFICULTY := {
	"gentle": Color(0.56, 0.82, 0.58),
	"moderate": Color(0.95, 0.78, 0.42),
	"hard": Color(0.95, 0.48, 0.38),
}


static func _box(bg: Color, border: Color, radius := 5, margin := 8) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = bg
	s.border_color = border
	s.set_border_width_all(1)
	s.set_corner_radius_all(radius)
	s.set_content_margin_all(margin)
	return s


static func _elevated_box(bg: Color, border: Color, radius := 6, margin := 12, shadow := 6) -> StyleBoxFlat:
	var s := _box(bg, border, radius, margin)
	s.shadow_color = Color(0.0, 0.0, 0.0, 0.42)
	s.shadow_size = shadow
	s.shadow_offset = Vector2(0, 2)
	return s


static func build() -> Theme:
	var t := Theme.new()
	t.default_font_size = FONT_SIZE
	t.set_stylebox("panel", "PanelContainer", _elevated_box(PANEL, LINE, 5, 12, 5))
	t.set_stylebox("panel", "Panel", _elevated_box(PANEL_SOLID, LINE, 5, 12, 5))
	for c in ["Label", "CheckBox", "CheckButton"]:
		t.set_color("font_color", c, TEXT)
	t.set_color("font_hover_color", "CheckBox", GOLD_BRIGHT)
	t.set_color("font_pressed_color", "CheckBox", TEXT)
	t.set_color("font_hover_pressed_color", "CheckBox", GOLD_BRIGHT)
	t.set_color("font_disabled_color", "CheckBox", Color(MUTED, 0.45))

	# Buttons: warm obsidian with antique gold hairline; burnished gold marks hover, focus and "on".
	var normal := _box(Color(0.95, 0.78, 0.44, 0.055), Color(ACCENT, 0.28), 4, 6)
	normal.content_margin_left = 12
	normal.content_margin_right = 12
	var hover := normal.duplicate()
	hover.bg_color = Color(ACCENT, 0.13)
	hover.border_color = Color(ACCENT, 0.58)
	var pressed := normal.duplicate()
	pressed.bg_color = Color(ACCENT, 0.22)
	pressed.border_color = Color(GOLD_BRIGHT, 0.82)
	var disabled := normal.duplicate()
	disabled.bg_color = Color(0.95, 0.78, 0.44, 0.018)
	disabled.border_color = Color(ACCENT, 0.12)
	var focus := _box(Color(0, 0, 0, 0), Color(GOLD_BRIGHT, 0.75), 4, 6)
	focus.draw_center = false
	for c in ["Button", "OptionButton", "MenuButton"]:
		t.set_stylebox("normal", c, normal)
		t.set_stylebox("hover", c, hover)
		t.set_stylebox("pressed", c, pressed)
		t.set_stylebox("hover_pressed", c, pressed)
		t.set_stylebox("disabled", c, disabled)
		t.set_stylebox("focus", c, focus)
		t.set_color("font_color", c, TEXT)
		t.set_color("font_hover_color", c, GOLD_BRIGHT)
		t.set_color("font_pressed_color", c, GOLD_BRIGHT)
		t.set_color("font_hover_pressed_color", c, GOLD_BRIGHT)
		t.set_color("font_disabled_color", c, Color(MUTED, 0.42))

	var field := _box(Color(0.028, 0.022, 0.017, 0.76), Color(ACCENT, 0.28), 4, 6)
	t.set_stylebox("normal", "LineEdit", field)
	t.set_stylebox("focus", "LineEdit", _box(Color(0.036, 0.028, 0.020, 0.88), Color(GOLD_BRIGHT, 0.75), 4, 6))
	t.set_color("font_color", "LineEdit", TEXT)
	t.set_color("font_placeholder_color", "LineEdit", Color(MUTED, 0.65))
	t.set_color("caret_color", "LineEdit", GOLD_BRIGHT)
	t.set_color("selection_color", "LineEdit", Color(ACCENT, 0.32))

	t.set_stylebox("panel", "PopupMenu", _elevated_box(Color(0.068, 0.055, 0.044, 0.985), Color(ACCENT, 0.42), 5, 6, 8))
	t.set_stylebox("hover", "PopupMenu", _box(Color(ACCENT, 0.18), Color(GOLD_BRIGHT, 0.52), 3, 4))
	t.set_color("font_color", "PopupMenu", TEXT)
	t.set_color("font_hover_color", "PopupMenu", GOLD_BRIGHT)
	t.set_color("font_disabled_color", "PopupMenu", Color(MUTED, 0.45))

	t.set_stylebox("panel", "TooltipPanel", _elevated_box(Color(0.068, 0.055, 0.044, 0.98), Color(ACCENT, 0.42), 4, 7, 6))
	t.set_color("font_color", "TooltipLabel", TEXT)

	t.set_stylebox("panel", "ItemList", _box(Color(0.030, 0.024, 0.019, 0.65), LINE, 4, 4))
	t.set_stylebox("selected", "ItemList", _box(Color(ACCENT, 0.18), Color(ACCENT, 0.55), 3, 4))
	t.set_stylebox("selected_focus", "ItemList", _box(Color(ACCENT, 0.24), Color(GOLD_BRIGHT, 0.78), 3, 4))
	t.set_color("font_color", "ItemList", TEXT)
	t.set_color("font_selected_color", "ItemList", GOLD_BRIGHT)

	# Sliders: antique bronze rail, burnished gold fill, celestial orb grabber.
	t.set_stylebox("slider", "HSlider", _box(Color(ACCENT, 0.16), Color(ACCENT, 0.14), 2, 2))
	t.set_stylebox("grabber_area", "HSlider", _box(Color(ACCENT, 0.56), Color(0, 0, 0, 0), 2, 2))
	t.set_stylebox("grabber_area_highlight", "HSlider", _box(Color(GOLD_BRIGHT, 0.80), Color(0, 0, 0, 0), 2, 2))
	t.set_icon("grabber", "HSlider", GildedOrnament.slider_grabber(false, false))
	t.set_icon("grabber_highlight", "HSlider", GildedOrnament.slider_grabber(true, false))
	t.set_icon("grabber_disabled", "HSlider", GildedOrnament.slider_grabber(false, true))

	t.set_stylebox("background", "ProgressBar", _box(Color(0.03, 0.024, 0.018, 0.72), Color(ACCENT, 0.22), 3, 0))
	t.set_stylebox("fill", "ProgressBar", _box(Color(ACCENT, 0.82), Color(0, 0, 0, 0), 3, 0))

	# Scrollbars: slim antique-gold grabber on dark obsidian rail.
	var sb_rail := _box(Color(0.025, 0.020, 0.016, 0.45), Color(0, 0, 0, 0), 3, 1)
	var sb_grab := _box(Color(ACCENT, 0.34), Color(GOLD_BRIGHT, 0.22), 3, 1)
	var sb_hot := _box(Color(ACCENT, 0.58), Color(GOLD_BRIGHT, 0.50), 3, 1)
	var sb_press := _box(Color(GOLD_BRIGHT, 0.76), Color(GOLD_BRIGHT, 0.70), 3, 1)
	for sb in ["VScrollBar", "HScrollBar"]:
		t.set_stylebox("scroll", sb, sb_rail)
		t.set_stylebox("scroll_focus", sb, sb_rail)
		t.set_stylebox("grabber", sb, sb_grab)
		t.set_stylebox("grabber_highlight", sb, sb_hot)
		t.set_stylebox("grabber_pressed", sb, sb_press)

	var sep := StyleBoxLine.new()
	sep.color = Color(ACCENT, 0.24)
	sep.thickness = 1
	t.set_stylebox("separator", "HSeparator", sep)
	return t


# A heading: set in the classical serif face; large titles take luminous gold leaf.
static func heading(text: String, size := FONT_SIZE + 2) -> Label:
	var l := Label.new()
	l.text = text
	ShellTheme.set_font_size(l, size)
	var is_title := size >= ShellTheme.TITLE - 2
	l.add_theme_font_override("font", ShellTheme.display() if is_title else ShellTheme.heading_font())
	l.add_theme_color_override("font_color", ShellTheme.GOLD_TITLE if is_title else ShellTheme.GOLD_SOFT)
	return l


# Small muted explanatory text that wraps.
static func note(text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	ShellTheme.set_font_size(l, ShellTheme.SMALL)
	l.add_theme_color_override("font_color", MUTED)
	return l


static func button(text: String, callback: Callable, toggle := false) -> Button:
	var b := Button.new()
	b.text = text
	b.toggle_mode = toggle
	b.pressed.connect(callback)
	ShellTheme.let_go(b)
	return b
