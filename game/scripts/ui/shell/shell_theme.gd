# Whole-game UI: the look of every screen (Game.theme). It extends UiTheme
# (warm obsidian charcoal panels, gold-leaf borders, warm ivory text) and pairs
# classical serif headings/titles/tabs (Alegreya) with crisp sans-serif body
# and tabular data (Alegreya Sans). People's own words stay in serif italics;
# gains are sage-emerald and losses terracotta-amber, always paired with words.
class_name ShellTheme
extends RefCounted

const MIN_FONT := 15
const BODY := 18
const SMALL := 16
const SECTION := 20
const TITLE := 28
const VOICE := 19

const SURFACE := Color(0.056, 0.046, 0.037, 0.965)
const WELL := Color(0.95, 0.78, 0.44, 0.055)     # quiet warm gilded ground behind fact groups
const TEXT := UiTheme.TEXT
const MUTED := UiTheme.MUTED
const ACCENT := UiTheme.ACCENT
const GOLD_TITLE := Color(0.99, 0.85, 0.50)      # major panel & dialog titles
const GOLD_SOFT := Color(0.98, 0.90, 0.74)       # section headings
const INK := Color(0.09, 0.062, 0.022)           # dark bronze ink on burnished gold
const GAIN := Color(0.56, 0.85, 0.60)
const LOSS := Color(0.98, 0.60, 0.34)
const MANA := Color(0.82, 0.76, 0.98)
const ACUMEN := Color(0.98, 0.82, 0.46)
const SPOKEN := Color(0.96, 0.91, 0.80)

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


# Classical upright serif (Alegreya variable weight) for titles, headers, and tabs.
static func _serif_face(key: String, weight: int, spacing := 0) -> Font:
	if not _fonts.has(key):
		var f := FontVariation.new()
		f.base_font = load(FONTS + "Alegreya.ttf")
		f.variation_opentype = {"wght": weight}
		f.opentype_features = {"lnum": 1, "tnum": 1}
		f.spacing_glyph = spacing
		_fonts[key] = f
	return _fonts[key]


static func display() -> Font:
	return _serif_face("serif_display", 600, 1)


static func heading_font() -> Font:
	return _serif_face("serif_heading", 580, 0)


static func serif() -> Font:
	return _serif_face("serif_regular", 460, 0)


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
	t.set_stylebox("panel", "PanelContainer", UiTheme._elevated_box(SURFACE, Color(ACCENT, 0.30), 5, 14, 6))
	# A panel whose content brings its own margins (the workspace, with its rules edge to edge).
	t.set_type_variation("BarePanel", "PanelContainer")
	t.set_stylebox("panel", "BarePanel", UiTheme._elevated_box(SURFACE, Color(ACCENT, 0.34), 5, 0, 8))
	# A dialog over the whole game.
	t.set_type_variation("DialogPanel", "PanelContainer")
	t.set_stylebox("panel", "DialogPanel", UiTheme._elevated_box(Color(SURFACE, 0.985), Color(ACCENT, 0.44), 6, 26, 12))
	# What the pointer says: close to the thing it is about.
	t.set_type_variation("TipPanel", "PanelContainer")
	t.set_stylebox("panel", "TipPanel", UiTheme._elevated_box(SURFACE, Color(ACCENT, 0.38), 5, 10, 6))

	# Gilded checkbox icons.
	t.set_icon("unchecked", "CheckBox", GildedOrnament.checkbox_icon(false, false))
	t.set_icon("checked", "CheckBox", GildedOrnament.checkbox_icon(true, false))
	t.set_icon("unchecked_disabled", "CheckBox", GildedOrnament.checkbox_icon(false, true))
	t.set_icon("checked_disabled", "CheckBox", GildedOrnament.checkbox_icon(true, true))

	for c in ["Button", "MenuButton", "OptionButton"]:
		t.set_font("font", c, medium())
	t.set_font("font", "PopupMenu", regular())
	t.set_constant("v_separation", "PopupMenu", 7)
	t.set_font_size("font_size", "TooltipLabel", px(SMALL))

	# The next thing to do: one to a page, burnished gold leaf with dark bronze ink.
	t.set_type_variation("PrimaryButton", "Button")
	t.set_stylebox("normal", "PrimaryButton", _filled(ACCENT, UiTheme.GOLD_BRIGHT))
	t.set_stylebox("hover", "PrimaryButton", _filled(ACCENT.lightened(0.16), Color(1.0, 0.95, 0.76)))
	t.set_stylebox("pressed", "PrimaryButton", _filled(ACCENT.darkened(0.10), ACCENT))
	t.set_stylebox("hover_pressed", "PrimaryButton", _filled(ACCENT.darkened(0.10), ACCENT))
	t.set_stylebox("disabled", "PrimaryButton", _filled(Color(ACCENT, 0.10), Color(ACCENT, 0.16)))
	t.set_font("font", "PrimaryButton", heading_font())
	for s in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color", "font_focus_color"]:
		t.set_color(s, "PrimaryButton", INK)
	t.set_color("font_disabled_color", "PrimaryButton", MUTED)

	# A whole row to press: a place, a partner, a change to make.
	t.set_type_variation("RowButton", "Button")
	t.set_stylebox("normal", "RowButton", _row(WELL, 10, Color(ACCENT, 0.14)))
	t.set_stylebox("hover", "RowButton", _row(Color(ACCENT, 0.13), 10, Color(ACCENT, 0.42)))
	t.set_stylebox("pressed", "RowButton", _row(Color(ACCENT, 0.22), 10, Color(UiTheme.GOLD_BRIGHT, 0.72)))
	t.set_stylebox("hover_pressed", "RowButton", _row(Color(ACCENT, 0.22), 10, Color(UiTheme.GOLD_BRIGHT, 0.72)))
	t.set_stylebox("disabled", "RowButton", _row(Color(ACCENT, 0.025), 10, Color(ACCENT, 0.06)))

	# Editorial hairline row: quiet navigation and lists without heavy stacked boxes.
	t.set_type_variation("ListRow", "Button")
	t.set_stylebox("normal", "ListRow", _list_row(Color(ACCENT, 0.0), Color(ACCENT, 0.16)))
	t.set_stylebox("hover", "ListRow", _list_row(Color(ACCENT, 0.09), Color(ACCENT, 0.44)))
	t.set_stylebox("pressed", "ListRow", _list_row(Color(ACCENT, 0.17), UiTheme.GOLD_BRIGHT))
	t.set_stylebox("hover_pressed", "ListRow", _list_row(Color(ACCENT, 0.17), UiTheme.GOLD_BRIGHT))
	t.set_stylebox("disabled", "ListRow", _list_row(Color(ACCENT, 0.0), Color(ACCENT, 0.08)))

	# Highlighted attention row: what needs the player's eye right now.
	t.set_type_variation("FocusRow", "Button")
	t.set_stylebox("normal", "FocusRow", _row(Color(ACCENT, 0.10), 11, Color(ACCENT, 0.42)))
	t.set_stylebox("hover", "FocusRow", _row(Color(ACCENT, 0.17), 11, Color(UiTheme.GOLD_BRIGHT, 0.72)))
	t.set_stylebox("pressed", "FocusRow", _row(Color(ACCENT, 0.24), 11, UiTheme.GOLD_BRIGHT))
	t.set_stylebox("hover_pressed", "FocusRow", _row(Color(ACCENT, 0.24), 11, UiTheme.GOLD_BRIGHT))
	t.set_stylebox("disabled", "FocusRow", _row(Color(ACCENT, 0.04), 11, Color(ACCENT, 0.14)))

	# Words that go somewhere: Back, close, a people's name.
	t.set_type_variation("QuietButton", "Button")
	t.set_stylebox("normal", "QuietButton", _quiet(Color(ACCENT, 0.0)))
	t.set_stylebox("hover", "QuietButton", _quiet(Color(ACCENT, 0.11)))
	t.set_stylebox("pressed", "QuietButton", _quiet(Color(ACCENT, 0.20)))
	t.set_stylebox("hover_pressed", "QuietButton", _quiet(Color(ACCENT, 0.20)))
	t.set_stylebox("disabled", "QuietButton", _quiet(Color(ACCENT, 0.0)))
	t.set_color("font_color", "QuietButton", MUTED)
	t.set_color("font_hover_color", "QuietButton", UiTheme.GOLD_BRIGHT)
	t.set_color("font_pressed_color", "QuietButton", ACCENT)

	# Tabs: classical serif, underlined with bright gold leaf when active.
	t.set_type_variation("TabButton", "Button")
	for s in ["normal", "disabled"]:
		t.set_stylebox(s, "TabButton", _tab(Color(ACCENT, 0.0), Color(ACCENT, 0.0)))
	t.set_stylebox("hover", "TabButton", _tab(Color(ACCENT, 0.08), Color(ACCENT, 0.30)))
	for s in ["pressed", "hover_pressed"]:
		t.set_stylebox(s, "TabButton", _tab(Color(ACCENT, 0.10), UiTheme.GOLD_BRIGHT))
	t.set_font("font", "TabButton", heading_font())
	t.set_color("font_color", "TabButton", MUTED)
	t.set_color("font_hover_color", "TabButton", GOLD_SOFT)
	for s in ["font_pressed_color", "font_hover_pressed_color"]:
		t.set_color(s, "TabButton", GOLD_TITLE)
	for c in ["TabBar", "TabContainer"]:
		t.set_stylebox("tab_selected", c, _tab(Color(ACCENT, 0.10), UiTheme.GOLD_BRIGHT))
		t.set_stylebox("tab_unselected", c, _tab(Color(ACCENT, 0.0), Color(ACCENT, 0.0)))
		t.set_stylebox("tab_hovered", c, _tab(Color(ACCENT, 0.08), Color(ACCENT, 0.30)))
		t.set_stylebox("tab_disabled", c, _tab(Color(ACCENT, 0.0), Color(ACCENT, 0.0)))
		t.set_color("font_selected_color", c, GOLD_TITLE)
		t.set_color("font_unselected_color", c, MUTED)
		t.set_color("font_hovered_color", c, GOLD_SOFT)
		t.set_color("font_disabled_color", c, Color(MUTED, 0.60))
		t.set_font("font", c, heading_font())

	# Keyboard focus: bright gold-leaf ring on every kind of button.
	for c in ["Button", "PrimaryButton", "RowButton", "ListRow", "FocusRow", "QuietButton", "TabButton"]:
		var ring := UiTheme._box(Color(0, 0, 0, 0), Color(UiTheme.GOLD_BRIGHT, 0.92), 5, 6)
		ring.draw_center = false
		ring.set_border_width_all(2)
		ring.set_expand_margin_all(2)
		t.set_stylebox("focus", c, ring)
	_theme = t
	return t


static func _filled(c: Color, rim := Color(0, 0, 0, 0)) -> StyleBoxFlat:
	var s := UiTheme._box(c, Color(rim, 0.65 if rim.a > 0.0 else 0.0), 4, 9)
	s.content_margin_left = 16
	s.content_margin_right = 16
	if c.a > 0.5:
		s.shadow_color = Color(0.95, 0.74, 0.32, 0.16)
		s.shadow_size = 4
		s.shadow_offset = Vector2(0, 1)
	return s


static func _tab(ground: Color, line: Color) -> StyleBoxFlat:
	var s := UiTheme._box(ground, line, 0, 6)
	s.set_border_width_all(0)
	s.border_width_bottom = 2
	s.content_margin_left = 7
	s.content_margin_right = 7
	return s


static func _row(c: Color, margin := 10, border := Color(0, 0, 0, 0)) -> StyleBoxFlat:
	return UiTheme._box(c, border, 4, margin)


static func _list_row(ground: Color, rule: Color) -> StyleBoxFlat:
	var s := UiTheme._box(ground, rule, 3, 8)
	s.set_border_width_all(0)
	s.border_width_bottom = 1
	s.content_margin_left = 6
	s.content_margin_right = 6
	return s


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
	l.begin_bulk_theme_override()
	set_font_size(l, size)
	l.add_theme_color_override("font_color", colour)
	if face != null:
		l.add_theme_font_override("font", face)
	l.end_bulk_theme_override()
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
static func row_button(content: Control, callback: Callable, spoken_name: String, kind := "RowButton") -> Button:
	var b := button("", callback, kind)
	b.accessibility_name = spoken_name
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var pad := 8 if kind == "ListRow" else (11 if kind == "FocusRow" else 10)
	content.mouse_filter = Control.MOUSE_FILTER_IGNORE
	b.add_child(content)
	content.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, pad)
	var fit := func():
		var want := content.get_combined_minimum_size().y + pad * 2.0
		if not is_equal_approx(b.custom_minimum_size.y, want):
			b.custom_minimum_size.y = want
	content.minimum_size_changed.connect(fit)
	fit.call()
	return b


# A list that scrolls down. The bar's room is kept while it is hidden: with AUTO, showing the bar narrows
# the text, a line wraps, the bar goes again, and wrapped labels report their height a step late, so the
# two chased each other within one frame until the game died. tools/ci.ps1 keeps every list built here.
static func scroller() -> ScrollContainer:
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.vertical_scroll_mode = ScrollContainer.SCROLL_MODE_RESERVE
	return scroll


# A dialog's inside: what it says scrolls if the window is too short, and the
# buttons at its foot stay in view. Returns [the middle, the foot].
static func dialog(panel: PanelContainer, width: float) -> Array:
	panel.theme_type_variation = "DialogPanel"
	GildedOrnament.decorate(panel, "dialog")
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 18)
	panel.add_child(column)
	var scroll := scroller()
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
			var room := maxf(180.0, panel.get_viewport_rect().size.y - 240.0)
			scroll.custom_minimum_size.y = minf(middle.get_combined_minimum_size().y, room)
			panel.reset_size.call_deferred()
	middle.minimum_size_changed.connect(fit)
	panel.visibility_changed.connect(fit)
	return [middle, foot]


static func empty(box: Control) -> void:
	for c in box.get_children():
		box.remove_child(c)
		c.queue_free()
