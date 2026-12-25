# Whole-game UI: the look of every screen (Game.theme). It extends UiTheme
# (graphite panels, hairlines, one amber accent) and gives
# each kind of thing one appearance: amber is the next thing to do and nothing
# else; headings are the text colour with weight; people's own words are in
# italics; a gain is green and a loss orange, always with a word beside it.
class_name ShellTheme
extends RefCounted

const MIN_FONT := 15
const BODY := 18
const SMALL := 16
const SECTION := 20
const TITLE := 28
const VOICE := 19

const SURFACE := Color(0.063, 0.071, 0.088, 0.965)
const WELL := Color(1, 1, 1, 0.05)               # a quiet ground behind a group of facts
const TEXT := UiTheme.TEXT
const MUTED := Color(0.76, 0.79, 0.84)
const ACCENT := UiTheme.ACCENT
const INK := Color(0.10, 0.075, 0.03)            # the text on amber
const GAIN := Color(0.58, 0.87, 0.66)
const LOSS := Color(1.0, 0.66, 0.34)
const MANA := Color(0.80, 0.74, 1.0)
const ACUMEN := Color(1.0, 0.83, 0.52)
const SPOKEN := Color(0.88, 0.91, 0.95)

const FONTS := "res://assets/fonts/"

static var text_scale := 1.0
static var _fonts := {}
static var _theme: Theme


static func px(base: int) -> int:
	return maxi(roundi(float(maxi(base, MIN_FONT)) * text_scale), roundi(float(MIN_FONT) * text_scale))


static func set_font_size(control: Control, base: int) -> void:
	control.set_meta("_base_fs", base)
	control.add_theme_font_size_override("font_size", px(base))


static func refresh_theme() -> void:
	if _theme == null:
		return
	_theme.default_font_size = px(BODY)
	_theme.set_font_size("font_size", "TooltipLabel", px(SMALL))


static func rescale_tree(node: Node) -> void:
	if node is Control:
		var c := node as Control
		if c.has_meta("_base_fs"):
			c.add_theme_font_size_override("font_size", px(int(c.get_meta("_base_fs"))))
		elif c.has_theme_font_size_override("font_size") and not c.has_meta("_fixed_fs"):
			var raw := c.get_theme_font_size("font_size")
			var base := maxi(roundi(float(raw) / maxf(text_scale, 0.5)), MIN_FONT)
			c.set_meta("_base_fs", base)
			c.add_theme_font_size_override("font_size", px(base))
		c.queue_redraw()
	for child in node.get_children():
		rescale_tree(child)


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
	t.default_font_size = px(BODY)
	t.set_stylebox("panel", "PanelContainer", UiTheme._box(SURFACE, Color(1, 1, 1, 0.10), 8, 14))
	# A panel whose content brings its own margins (the workspace, with its rules edge to edge).
	t.set_type_variation("BarePanel", "PanelContainer")
	t.set_stylebox("panel", "BarePanel", UiTheme._box(SURFACE, Color(1, 1, 1, 0.10), 8, 0))
	# A dialog over the whole game.
	t.set_type_variation("DialogPanel", "PanelContainer")
	t.set_stylebox("panel", "DialogPanel", UiTheme._box(Color(SURFACE, 0.985), Color(1, 1, 1, 0.12), 10, 26))
	# What the pointer says: close to the thing it is about.
	t.set_type_variation("TipPanel", "PanelContainer")
	t.set_stylebox("panel", "TipPanel", UiTheme._box(SURFACE, Color(1, 1, 1, 0.14), 6, 10))
	t.set_icon("unchecked", "CheckBox", _empty_box())
	for c in ["Button", "MenuButton", "OptionButton"]:
		t.set_font("font", c, medium())
	t.set_font("font", "PopupMenu", regular())
	t.set_constant("v_separation", "PopupMenu", 7)
	t.set_font_size("font_size", "TooltipLabel", px(SMALL))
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
	# One of a few ways to look at the same thing.
	t.set_type_variation("TabButton", "Button")
	for s in ["normal", "disabled"]:
		t.set_stylebox(s, "TabButton", _tab(Color(1, 1, 1, 0.0), Color(1, 1, 1, 0.0)))
	t.set_stylebox("hover", "TabButton", _tab(Color(1, 1, 1, 0.07), Color(1, 1, 1, 0.0)))
	for s in ["pressed", "hover_pressed"]:
		t.set_stylebox(s, "TabButton", _tab(Color(1, 1, 1, 0.0), ACCENT))
	t.set_color("font_color", "TabButton", MUTED)
	for s in ["font_pressed_color", "font_hover_pressed_color"]:
		t.set_color(s, "TabButton", TEXT)
	for c in ["TabBar", "TabContainer"]:
		t.set_stylebox("tab_selected", c, _tab(Color(1, 1, 1, 0.0), ACCENT))
		t.set_stylebox("tab_unselected", c, _tab(Color(1, 1, 1, 0.0), Color(1, 1, 1, 0.0)))
		t.set_stylebox("tab_hovered", c, _tab(Color(1, 1, 1, 0.07), Color(1, 1, 1, 0.0)))
		t.set_stylebox("tab_disabled", c, _tab(Color(1, 1, 1, 0.0), Color(1, 1, 1, 0.0)))
		t.set_color("font_selected_color", c, TEXT)
		t.set_color("font_unselected_color", c, MUTED)
		t.set_color("font_hovered_color", c, TEXT)
		t.set_font("font", c, medium())
	# Keyboard focus is plain to see on every kind of button.
	for c in ["Button", "PrimaryButton", "RowButton", "QuietButton", "TabButton"]:
		var ring := UiTheme._box(Color(0, 0, 0, 0), Color(1, 1, 1, 0.9), 6, 6)
		ring.draw_center = false
		ring.set_border_width_all(2)
		ring.set_expand_margin_all(2)
		t.set_stylebox("focus", c, ring)
	_theme = t
	return t


# An unticked box: Godot's own can't be seen on this ground.
static func _empty_box() -> Texture2D:
	var im := Image.create_empty(16, 16, false, Image.FORMAT_RGBA8)
	im.fill_rect(Rect2i(1, 1, 14, 14), Color(MUTED, 0.9))
	im.fill_rect(Rect2i(2, 2, 12, 12), Color(0, 0, 0, 0))
	return ImageTexture.create_from_image(im)


static func _filled(c: Color) -> StyleBoxFlat:
	var s := UiTheme._box(c, Color(c, 0.0), 6, 9)
	s.content_margin_left = 16
	s.content_margin_right = 16
	return s


static func _tab(ground: Color, line: Color) -> StyleBoxFlat:
	var s := UiTheme._box(ground, line, 0, 6)
	s.set_border_width_all(0)
	s.border_width_bottom = 2
	s.content_margin_left = 9
	s.content_margin_right = 9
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
	set_font_size(l, size)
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


# A dialog's inside: what it says scrolls if the window is too short, and the
# buttons at its foot stay in view. Returns [the middle, the foot].
static func dialog(panel: PanelContainer, width: float) -> Array:
	panel.theme_type_variation = "DialogPanel"
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 20)
	panel.add_child(column)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.follow_focus = true
	column.add_child(scroll)
	var middle := VBoxContainer.new()
	middle.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	middle.custom_minimum_size.x = width
	middle.add_theme_constant_override("separation", 8)
	var inset := MarginContainer.new()   # clear of the scroll bar
	inset.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	inset.add_theme_constant_override("margin_right", 10)
	scroll.add_child(inset)
	inset.add_child(middle)
	var foot := HBoxContainer.new()
	foot.alignment = BoxContainer.ALIGNMENT_END
	foot.add_theme_constant_override("separation", 10)
	column.add_child(foot)
	var fit := func():
		if panel.is_inside_tree():
			var room := panel.get_viewport_rect().size.y - 184.0
			scroll.custom_minimum_size.y = minf(middle.get_combined_minimum_size().y, room)
			panel.reset_size.call_deferred()
	middle.minimum_size_changed.connect(fit)
	panel.visibility_changed.connect(fit)
	return [middle, foot]


static func empty(box: Control) -> void:
	for c in box.get_children():
		box.remove_child(c)
		c.queue_free()
