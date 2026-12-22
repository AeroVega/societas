# Whole-game UI: the look the shared shell and its pages use. It extends the
# one theme (UiTheme: graphite panels, hairlines, one amber accent) and gives
# each kind of thing one appearance: amber is the next thing to do and nothing
# else; headings are the text colour with weight; people's own words are in
# italics; a gain is green and a loss orange, always with a word beside it.
class_name ShellTheme
extends RefCounted

const BODY := 17
const SMALL := 15
const SECTION := 18
const TITLE := 27
const VOICE := 18

const SURFACE := Color(0.063, 0.071, 0.088, 0.965)
const WELL := Color(1, 1, 1, 0.045)              # a quiet ground behind a group of facts
const TEXT := UiTheme.TEXT
const MUTED := Color(0.70, 0.735, 0.785)
const ACCENT := UiTheme.ACCENT
const INK := Color(0.10, 0.075, 0.03)            # the text on amber
const GAIN := Color(0.58, 0.87, 0.66)
const LOSS := Color(1.0, 0.66, 0.34)
const MANA := Color(0.80, 0.74, 1.0)
const ACUMEN := Color(1.0, 0.83, 0.52)
const SPOKEN := Color(0.86, 0.89, 0.93)

const FONTS := "res://assets/fonts/"

static var _fonts := {}
static var _theme: Theme


# A face with lining figures of one width: numbers line up and stay put as they change.
static func font(face: String) -> Font:
	if not _fonts.has(face):
		var f := FontVariation.new()
		f.base_font = load(FONTS + face + ".ttf")
		f.opentype_features = {"lnum": 1, "tnum": 1}
		_fonts[face] = f
	return _fonts[face]


static func regular() -> Font:
	return font("AlegreyaSans-Regular")


static func medium() -> Font:
	return font("AlegreyaSans-Medium")


static func bold() -> Font:
	return font("AlegreyaSans-Bold")


static func spoken() -> Font:
	return font("Alegreya-Italic")


static func theme() -> Theme:
	if _theme != null:
		return _theme
	var t := UiTheme.build()
	t.default_font = regular()
	t.default_font_size = BODY
	t.set_stylebox("panel", "PanelContainer", UiTheme._box(SURFACE, Color(1, 1, 1, 0.10), 8, 0))
	for c in ["Button", "MenuButton", "OptionButton"]:
		t.set_font("font", c, medium())
	t.set_font("font", "PopupMenu", regular())
	t.set_constant("v_separation", "PopupMenu", 7)
	t.set_font_size("font_size", "TooltipLabel", SMALL)
	# The next thing to do: one to a page, at its foot.
	t.set_type_variation("PrimaryButton", "Button")
	t.set_stylebox("normal", "PrimaryButton", _filled(ACCENT))
	t.set_stylebox("hover", "PrimaryButton", _filled(ACCENT.lightened(0.18)))
	t.set_stylebox("pressed", "PrimaryButton", _filled(ACCENT.darkened(0.12)))
	t.set_stylebox("hover_pressed", "PrimaryButton", _filled(ACCENT.darkened(0.12)))
	t.set_stylebox("disabled", "PrimaryButton", _filled(Color(1, 1, 1, 0.07)))
	t.set_font("font", "PrimaryButton", bold())
	for s in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color", "font_focus_color"]:
		t.set_color(s, "PrimaryButton", INK)
	t.set_color("font_disabled_color", "PrimaryButton", MUTED)
	# A whole row to press: a place, a partner, a change to make.
	t.set_type_variation("RowButton", "Button")
	t.set_stylebox("normal", "RowButton", _row(WELL))
	t.set_stylebox("hover", "RowButton", _row(Color(1, 1, 1, 0.105)))
	t.set_stylebox("pressed", "RowButton", _row(Color(ACCENT, 0.20)))
	t.set_stylebox("hover_pressed", "RowButton", _row(Color(ACCENT, 0.20)))
	t.set_stylebox("disabled", "RowButton", _row(Color(1, 1, 1, 0.02)))
	# Words that go somewhere: Back, close, a people's name.
	t.set_type_variation("QuietButton", "Button")
	t.set_stylebox("normal", "QuietButton", _quiet(Color(1, 1, 1, 0.0)))
	t.set_stylebox("hover", "QuietButton", _quiet(Color(1, 1, 1, 0.10)))
	t.set_stylebox("pressed", "QuietButton", _quiet(Color(ACCENT, 0.20)))
	t.set_stylebox("hover_pressed", "QuietButton", _quiet(Color(ACCENT, 0.20)))
	t.set_stylebox("disabled", "QuietButton", _quiet(Color(1, 1, 1, 0.0)))
	t.set_color("font_color", "QuietButton", MUTED)
	# Keyboard focus is plain to see on every kind of button.
	for c in ["Button", "PrimaryButton", "RowButton", "QuietButton"]:
		var ring := UiTheme._box(Color(0, 0, 0, 0), Color(1, 1, 1, 0.9), 6, 6)
		ring.draw_center = false
		ring.set_border_width_all(2)
		ring.set_expand_margin_all(2)
		t.set_stylebox("focus", c, ring)
	_theme = t
	return t


static func _filled(c: Color) -> StyleBoxFlat:
	var s := UiTheme._box(c, Color(c, 0.0), 6, 9)
	s.content_margin_left = 16
	s.content_margin_right = 16
	return s


static func _row(c: Color, margin := 10) -> StyleBoxFlat:
	return UiTheme._box(c, Color(1, 1, 1, 0.0), 6, margin)


# Its words line up with the text around it; its ground reaches past them.
static func _quiet(c: Color) -> StyleBoxFlat:
	var s := _row(c, 4)
	s.content_margin_left = 0
	s.content_margin_right = 0
	s.expand_margin_left = 6
	s.expand_margin_right = 6
	return s


static func label(text: String, size := BODY, colour := TEXT, face: Font = null, wrap := true) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", colour)
	if face != null:
		l.add_theme_font_override("font", face)
	if wrap:
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


# A click leaves no focus behind (Space is pause, not "press that again");
# a button reached with Tab keeps it.
static func let_go(b: BaseButton) -> BaseButton:
	b.gui_input.connect(func(event: InputEvent):
		if event is InputEventMouseButton and not event.pressed:
			(func(): if is_instance_valid(b) and b.is_inside_tree(): b.release_focus()).call_deferred())
	return b


static func button(text: String, callback: Callable, kind := "") -> Button:
	var b := Button.new()
	b.text = text
	if kind != "":
		b.theme_type_variation = kind
	b.pressed.connect(callback)
	let_go(b)
	return b


# A button that is a whole row: `content` lays out inside it and sets its height.
static func row_button(content: Control, callback: Callable, spoken_name: String) -> Button:
	var b := button("", callback, "RowButton")
	b.accessibility_name = spoken_name
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	content.mouse_filter = Control.MOUSE_FILTER_IGNORE
	b.add_child(content)
	content.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 10)
	var fit := func():
		b.custom_minimum_size.y = content.get_combined_minimum_size().y + 20.0
	content.minimum_size_changed.connect(fit)
	fit.call()
	return b
