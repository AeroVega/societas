# How the opening's screens look: charcoal and gold, and the upright of the family the game's
# spoken words are set in. The title, the new-game screen and what opens over them share it.
class_name OpeningLook
extends RefCounted

const GOLD := Color(0.98, 0.78, 0.42)
const IVORY := Color(1.0, 0.93, 0.80)
const DIM := Color(0.80, 0.70, 0.57)
const CHARCOAL := Color(0.052, 0.041, 0.034)

static var _theme: Theme


# The upright serif, with its letters set a little apart (a share of the size).
static func serif(size: int, apart := 0.0, weight := 400) -> Font:
	var f := FontVariation.new()
	f.base_font = load("res://assets/fonts/Alegreya.ttf")
	f.variation_opentype = {"wght": weight}
	f.opentype_features = {"lnum": 1}
	f.spacing_glyph = roundi(size * apart)
	return f


# The game's theme on warm ground, slightly translucent over the young star's field.
static func theme() -> Theme:
	if _theme != null:
		return _theme
	var t: Theme = Game.theme.duplicate(true)
	for kind in ["PanelContainer", "DialogPanel", "BarePanel"]:
		var s: StyleBoxFlat = t.get_stylebox("panel", kind)
		s.bg_color = Color(CHARCOAL, 0.94)
		s.border_color = Color(GOLD, 0.34 if kind == "DialogPanel" else 0.28)
	_theme = t
	return t


static func refresh_theme() -> void:
	if _theme == null:
		return
	_theme.default_font_size = ShellTheme.px(ShellTheme.BODY)
	_theme.set_font_size("font_size", "TooltipLabel", ShellTheme.px(ShellTheme.SMALL))


# A line of the title's menu: words alone. The one under the pointer or the keys is gold, with a
# short stroke of gold before it.
static func menu_item(text: String, callback: Callable, size: int) -> Button:
	var b := Button.new()
	b.text = text
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	b.add_theme_font_override("font", serif(size, 0.055, 440))
	b.add_theme_font_size_override("font_size", size)
	var rest := StyleBoxEmpty.new()
	rest.set_content_margin_all(size * 0.16)
	rest.content_margin_left = 0
	rest.content_margin_right = size * 0.5
	for state in ["normal", "hover", "pressed", "hover_pressed", "disabled"]:
		b.add_theme_stylebox_override(state, rest)
	var mark := StyleBoxFlat.new()
	mark.draw_center = false
	mark.border_color = GOLD
	mark.border_width_left = 2
	mark.expand_margin_left = size * 0.55
	mark.expand_margin_top = -size * 0.34
	mark.expand_margin_bottom = -size * 0.34
	b.add_theme_stylebox_override("focus", mark)
	b.add_theme_color_override("font_color", IVORY)
	for state in ["font_hover_color", "font_focus_color", "font_pressed_color", "font_hover_pressed_color"]:
		b.add_theme_color_override(state, GOLD)
	b.add_theme_color_override("font_outline_color", Color(0.02, 0.012, 0.008, 0.75))
	b.add_theme_constant_override("outline_size", maxi(roundi(size * 0.14), 3))
	b.pressed.connect(callback)
	# One line is lit at a time, whether by the pointer or by the keys.
	b.mouse_entered.connect(b.grab_focus)
	return b


# Darkness from the left edge, for words to stand on.
static func shade(reach: float, strength: float) -> TextureRect:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 0.42, 1.0])
	g.colors = PackedColorArray([Color(0.010, 0.006, 0.004, strength), Color(0.010, 0.006, 0.004, strength * 0.62), Color(0.010, 0.006, 0.004, 0.0)])
	var t := GradientTexture2D.new()
	t.gradient = g
	t.width = 256
	t.height = 4
	var r := TextureRect.new()
	r.texture = t
	r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	r.stretch_mode = TextureRect.STRETCH_SCALE
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	r.set_anchors_preset(Control.PRESET_FULL_RECT)
	r.anchor_right = reach
	return r
