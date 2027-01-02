# The interface's icons (sprint 9): one drawn set, one stroke weight, so a
# short label or a glyph can stand where a sentence used to. Each icon is
# drawn in a unit square (0..1, y down) scaled into the rect it is given;
# nothing is a font glyph or a picture file.
#
#   UiIcons.draw(canvas_item, "rain", rect, colour)
#   UiIcons.view("rain", 18)   a Control that draws one icon
class_name UiIcons
extends RefCounted

const STROKE := 1.6   # at 18 px; scales with the icon


# A Control that draws one icon at its size.
class IconView extends Control:
	var kind := ""
	var colour := Color.WHITE
	var fill := Color(0, 0, 0, 0)   # a disc behind the icon (a people's swatch), if any

	func _init(k := "", size_px := 18.0, c := Color.WHITE) -> void:
		kind = k
		colour = c
		custom_minimum_size = Vector2(size_px, size_px)
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func set_kind(k: String, c := Color(-1, 0, 0)) -> void:
		kind = k
		if c.r >= 0.0:
			colour = c
		queue_redraw()

	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size)
		if fill.a > 0.0:
			draw_circle(r.get_center(), minf(r.size.x, r.size.y) * 0.5, fill)
			r = r.grow(-minf(r.size.x, r.size.y) * 0.2)
		if kind != "":
			# Subtle engraved umber shadow gives drawn icons a carved gold-leaf presence.
			var sr := Rect2(r.position + Vector2(0.0, 0.9), r.size)
			UiIcons.draw(self, kind, sr, Color(0.03, 0.02, 0.01, colour.a * 0.50))
			UiIcons.draw(self, kind, r, colour)


static func view(kind: String, size_px := 18.0, c := UiTheme.TEXT) -> IconView:
	return IconView.new(kind, size_px, c)


# A flat button that shows an icon (and optionally a short label after it).
static func button(kind: String, tip: String, callback: Callable, label := "", size_px := 18.0) -> Button:
	var b := Button.new()
	b.focus_mode = Control.FOCUS_ALL
	b.accessibility_name = label if label != "" else kind.capitalize()
	b.tooltip_text = tip
	b.pressed.connect(callback)
	ShellTheme.let_go(b)
	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 6)
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	var icon := view(kind, size_px)
	icon.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(icon)
	if label != "":
		var l := Label.new()
		l.text = label
		l.mouse_filter = Control.MOUSE_FILTER_IGNORE
		row.add_child(l)
	b.add_child(row)
	row.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 6)
	# The button grows with its row (a count or a cost that changes).
	var fit := func():
		var m := row.get_combined_minimum_size()
		b.custom_minimum_size = Vector2(maxf(m.x + 18.0, size_px + 16.0), maxf(m.y, size_px) + 14.0)
	row.minimum_size_changed.connect(fit)
	fit.call()
	b.set_meta("icon", icon)
	return b


static func _p(r: Rect2, x: float, y: float) -> Vector2:
	return r.position + Vector2(x * r.size.x, y * r.size.y)


static func _line(ci: CanvasItem, r: Rect2, pts: Array, c: Color, w: float, closed := false) -> void:
	var out := PackedVector2Array()
	for p in pts:
		out.append(_p(r, p[0], p[1]))
	if closed:
		out.append(out[0])
	ci.draw_polyline(out, c, w, true)


static func _arc(ci: CanvasItem, r: Rect2, cx: float, cy: float, rad: float, a0: float, a1: float, c: Color, w: float) -> void:
	var s := minf(r.size.x, r.size.y)
	ci.draw_arc(_p(r, cx, cy), rad * s, a0, a1, 24, c, w, true)


static func _dot(ci: CanvasItem, r: Rect2, cx: float, cy: float, rad: float, c: Color) -> void:
	ci.draw_circle(_p(r, cx, cy), rad * minf(r.size.x, r.size.y), c, true, -1.0, true)


static func _poly(ci: CanvasItem, r: Rect2, pts: Array, c: Color) -> void:
	var out := PackedVector2Array()
	for p in pts:
		out.append(_p(r, p[0], p[1]))
	ci.draw_colored_polygon(out, c)


static func draw(ci: CanvasItem, kind: String, rect: Rect2, c: Color) -> void:
	var s := minf(rect.size.x, rect.size.y)
	var r := Rect2(rect.get_center() - Vector2(s, s) * 0.5, Vector2(s, s))
	var w := maxf(1.2, STROKE * s / 18.0)
	match kind:
		"pause":
			_poly(ci, r, [[0.26, 0.2], [0.42, 0.2], [0.42, 0.8], [0.26, 0.8]], c)
			_poly(ci, r, [[0.58, 0.2], [0.74, 0.2], [0.74, 0.8], [0.58, 0.8]], c)
		"play":
			_poly(ci, r, [[0.3, 0.18], [0.8, 0.5], [0.3, 0.82]], c)
		"slower":
			_line(ci, r, [[0.62, 0.22], [0.34, 0.5], [0.62, 0.78]], c, w * 1.2)
		"faster":
			_line(ci, r, [[0.38, 0.22], [0.66, 0.5], [0.38, 0.78]], c, w * 1.2)
		"skip":
			_poly(ci, r, [[0.14, 0.24], [0.46, 0.5], [0.14, 0.76]], c)
			_poly(ci, r, [[0.46, 0.24], [0.78, 0.5], [0.46, 0.76]], c)
			_poly(ci, r, [[0.8, 0.24], [0.88, 0.24], [0.88, 0.76], [0.8, 0.76]], c)
		"bell":
			_line(ci, r, [[0.24, 0.7], [0.3, 0.6], [0.3, 0.42]], c, w)
			_arc(ci, r, 0.5, 0.42, 0.2, PI, TAU, c, w)
			_line(ci, r, [[0.7, 0.42], [0.7, 0.6], [0.76, 0.7], [0.24, 0.7]], c, w)
			_arc(ci, r, 0.5, 0.76, 0.07, 0.0, PI, c, w)
		"record":   # a book, open
			_line(ci, r, [[0.5, 0.28], [0.5, 0.8]], c, w)
			_line(ci, r, [[0.5, 0.28], [0.34, 0.22], [0.14, 0.24], [0.14, 0.74], [0.34, 0.72], [0.5, 0.8]], c, w)
			_line(ci, r, [[0.5, 0.28], [0.66, 0.22], [0.86, 0.24], [0.86, 0.74], [0.66, 0.72], [0.5, 0.8]], c, w)
		"atlas":   # a compass rose inside a meridian ring: the planet's memory
			_arc(ci, r, 0.5, 0.5, 0.38, 0.0, TAU, c, w)
			_line(ci, r, [[0.5, 0.14], [0.58, 0.42], [0.86, 0.5], [0.58, 0.58], [0.5, 0.86], [0.42, 0.58], [0.14, 0.5], [0.42, 0.42]], c, w, true)
			_dot(ci, r, 0.5, 0.5, 0.055, c)
		"voices":   # a speech bubble
			_line(ci, r, [[0.16, 0.24], [0.84, 0.24], [0.84, 0.66], [0.46, 0.66], [0.28, 0.82], [0.3, 0.66], [0.16, 0.66]], c, w, true)
			_dot(ci, r, 0.34, 0.45, 0.04, c)
			_dot(ci, r, 0.5, 0.45, 0.04, c)
			_dot(ci, r, 0.66, 0.45, 0.04, c)
		"menu":
			for y in [0.3, 0.5, 0.7]:
				_line(ci, r, [[0.2, y], [0.8, y]], c, w)
		"help":
			_arc(ci, r, 0.5, 0.5, 0.36, 0.0, TAU, c, w)
			_arc(ci, r, 0.5, 0.4, 0.12, PI * 1.05, PI * 2.4, c, w)
			_line(ci, r, [[0.53, 0.5], [0.5, 0.58], [0.5, 0.62]], c, w)
			_dot(ci, r, 0.5, 0.72, 0.035, c)
		"close_view":   # mountains: the land close up
			_line(ci, r, [[0.1, 0.78], [0.38, 0.32], [0.54, 0.56], [0.66, 0.42], [0.9, 0.78]], c, w)
			_line(ci, r, [[0.1, 0.78], [0.9, 0.78]], c, w)
		"planet":
			_arc(ci, r, 0.5, 0.5, 0.36, 0.0, TAU, c, w)
			_line(ci, r, [[0.14, 0.5], [0.86, 0.5]], c, w * 0.8)
			ci.draw_set_transform(_p(r, 0.5, 0.5), 0.0, Vector2(0.45, 1.0))
			ci.draw_arc(Vector2.ZERO, 0.36 * s, 0.0, TAU, 32, c, w * 0.8, true)
			ci.draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
		"weather":   # a turning storm: an eye and two arms
			_arc(ci, r, 0.5, 0.5, 0.11, 0.0, TAU, c, w)
			_arc(ci, r, 0.5, 0.5, 0.25, PI * 0.85, PI * 1.95, c, w)
			_arc(ci, r, 0.5, 0.5, 0.25, -PI * 0.15, PI * 0.95, c, w)
			_line(ci, r, [[0.27, 0.62], [0.14, 0.72]], c, w)
			_line(ci, r, [[0.73, 0.38], [0.86, 0.28]], c, w)
		"rain":
			_arc(ci, r, 0.38, 0.42, 0.14, PI * 0.9, PI * 1.9, c, w)
			_arc(ci, r, 0.6, 0.38, 0.17, PI * 1.15, PI * 2.1, c, w)
			_line(ci, r, [[0.22, 0.5], [0.8, 0.5]], c, w)
			for x in [0.32, 0.5, 0.68]:
				_line(ci, r, [[x + 0.04, 0.62], [x - 0.04, 0.84]], c, w)
		"sun":
			_arc(ci, r, 0.5, 0.5, 0.16, 0.0, TAU, c, w)
			for i in 8:
				var a := TAU * i / 8.0
				var d := Vector2(cos(a), sin(a))
				_line(ci, r, [[0.5 + d.x * 0.27, 0.5 + d.y * 0.27], [0.5 + d.x * 0.38, 0.5 + d.y * 0.38]], c, w)
		"cold":
			for i in 3:
				var ray := Vector2.from_angle(float(i) * PI / 3.0)
				var a := Vector2(0.5, 0.5) - ray * 0.39
				var b := Vector2(0.5, 0.5) + ray * 0.39
				_line(ci, r, [[a.x, a.y], [b.x, b.y]], c, w)
		"river":
			var pts: Array = []
			for i in 13:
				var x := 0.12 + 0.76 * i / 12.0
				pts.append([x, 0.4 + 0.1 * sin(i * 0.9)])
			_line(ci, r, pts, c, w * 1.3)
			pts.clear()
			for i in 13:
				var x := 0.12 + 0.76 * i / 12.0
				pts.append([x, 0.64 + 0.1 * sin(i * 0.9)])
			_line(ci, r, pts, c, w * 1.3)
		"mana":
			_line(ci, r, [[0.5, 0.14], [0.8, 0.44], [0.5, 0.86], [0.2, 0.44]], c, w, true)
			_line(ci, r, [[0.2, 0.44], [0.8, 0.44]], c, w * 0.8)
			_line(ci, r, [[0.38, 0.44], [0.5, 0.86], [0.62, 0.44]], c, w * 0.8)
		"warning":
			_line(ci, r, [[0.5, 0.14], [0.88, 0.82], [0.12, 0.82]], c, w, true)
			_line(ci, r, [[0.5, 0.38], [0.5, 0.6]], c, w * 1.2)
			_dot(ci, r, 0.5, 0.71, 0.04, c)
		"hunger":   # an empty bowl
			_arc(ci, r, 0.5, 0.42, 0.34, 0.0, PI, c, w)
			_line(ci, r, [[0.14, 0.42], [0.86, 0.42]], c, w)
			_line(ci, r, [[0.38, 0.84], [0.62, 0.84]], c, w)
		"raid":   # a torch's flame
			_line(ci, r, [[0.5, 0.12], [0.68, 0.38], [0.66, 0.6], [0.5, 0.74], [0.34, 0.6], [0.36, 0.4], [0.44, 0.48], [0.5, 0.12]], c, w)
			_line(ci, r, [[0.5, 0.74], [0.5, 0.9]], c, w)
		"war":   # crossed spears
			_line(ci, r, [[0.16, 0.86], [0.8, 0.22]], c, w)
			_line(ci, r, [[0.84, 0.86], [0.2, 0.22]], c, w)
			_poly(ci, r, [[0.86, 0.12], [0.86, 0.3], [0.72, 0.26], [0.74, 0.16]], c)
			_poly(ci, r, [[0.14, 0.12], [0.14, 0.3], [0.28, 0.26], [0.26, 0.16]], c)
		"peace":   # an open hand of two curves meeting: two arrows that no longer cross
			_line(ci, r, [[0.16, 0.5], [0.84, 0.5]], c, w)
			_arc(ci, r, 0.5, 0.5, 0.36, 0.0, TAU, c, w)
		"trade":   # two arrows, there and back
			_line(ci, r, [[0.14, 0.36], [0.84, 0.36]], c, w)
			_line(ci, r, [[0.68, 0.22], [0.84, 0.36], [0.68, 0.5]], c, w)
			_line(ci, r, [[0.86, 0.66], [0.16, 0.66]], c, w)
			_line(ci, r, [[0.32, 0.52], [0.16, 0.66], [0.32, 0.8]], c, w)
		"boat":   # sprint 11: a hull and a sail
			_line(ci, r, [[0.12, 0.66], [0.88, 0.66], [0.74, 0.84], [0.26, 0.84], [0.12, 0.66]], c, w)
			_line(ci, r, [[0.5, 0.66], [0.5, 0.12]], c, w)
			_poly(ci, r, [[0.54, 0.16], [0.54, 0.58], [0.82, 0.58]], c)
		"met":   # a dashed line between two points
			_dot(ci, r, 0.16, 0.5, 0.07, c)
			_dot(ci, r, 0.84, 0.5, 0.07, c)
			for x in [0.3, 0.46, 0.62]:
				_line(ci, r, [[x, 0.5], [x + 0.08, 0.5]], c, w)
		"story":   # a spark: a remembered thing
			_line(ci, r, [[0.5, 0.12], [0.58, 0.42], [0.88, 0.5], [0.58, 0.58], [0.5, 0.88], [0.42, 0.58], [0.12, 0.5], [0.42, 0.42]], c, w, true)
		"people":   # two figures
			_arc(ci, r, 0.38, 0.32, 0.1, 0.0, TAU, c, w)
			_arc(ci, r, 0.38, 0.86, 0.26, PI * 1.1, PI * 1.9, c, w)
			_arc(ci, r, 0.68, 0.38, 0.08, 0.0, TAU, c, w)
			_arc(ci, r, 0.7, 0.86, 0.2, PI * 1.2, PI * 1.85, c, w)
		"village":
			_line(ci, r, [[0.18, 0.84], [0.18, 0.5], [0.5, 0.22], [0.82, 0.5], [0.82, 0.84], [0.18, 0.84]], c, w)
			_line(ci, r, [[0.42, 0.84], [0.42, 0.62], [0.58, 0.62], [0.58, 0.84]], c, w)
		"volcano":   # a cone with a plume over its mouth
			_line(ci, r, [[0.1, 0.84], [0.4, 0.4], [0.6, 0.4], [0.9, 0.84]], c, w)
			_line(ci, r, [[0.5, 0.32], [0.42, 0.22], [0.52, 0.12]], c, w * 0.8)
			_line(ci, r, [[0.58, 0.3], [0.66, 0.2]], Color(c, c.a * 0.6), w * 0.8)
		"salt":   # a crystal
			_line(ci, r, [[0.5, 0.14], [0.82, 0.32], [0.82, 0.68], [0.5, 0.86], [0.18, 0.68], [0.18, 0.32]], c, w, true)
			_line(ci, r, [[0.18, 0.32], [0.5, 0.5], [0.82, 0.32]], c, w * 0.8)
			_line(ci, r, [[0.5, 0.5], [0.5, 0.86]], c, w * 0.8)
		"farm":   # an ear of grain
			_line(ci, r, [[0.5, 0.9], [0.5, 0.18]], c, w)
			for y in [0.3, 0.46, 0.62]:
				_line(ci, r, [[0.5, y + 0.1], [0.34, y], [0.36, y - 0.08]], c, w)
				_line(ci, r, [[0.5, y + 0.1], [0.66, y], [0.64, y - 0.08]], c, w)
		"river_farm":
			_line(ci, r, [[0.42, 0.66], [0.42, 0.14]], c, w)
			for y in [0.24, 0.38]:
				_line(ci, r, [[0.42, y + 0.1], [0.3, y], [0.32, y - 0.06]], c, w)
				_line(ci, r, [[0.42, y + 0.1], [0.54, y], [0.52, y - 0.06]], c, w)
			var pts2: Array = []
			for i in 9:
				pts2.append([0.12 + 0.76 * i / 8.0, 0.8 + 0.06 * sin(i * 1.3)])
			_line(ci, r, pts2, c, w)
		"herd":   # horns over a head
			_arc(ci, r, 0.5, 0.58, 0.18, 0.0, TAU, c, w)
			_line(ci, r, [[0.36, 0.46], [0.22, 0.36], [0.18, 0.2]], c, w)
			_line(ci, r, [[0.64, 0.46], [0.78, 0.36], [0.82, 0.2]], c, w)
		"fish":
			ci.draw_set_transform(_p(r, 0.44, 0.5), 0.0, Vector2(1.0, 0.6))
			ci.draw_arc(Vector2.ZERO, 0.28 * s, 0.0, TAU, 28, c, w, true)
			ci.draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
			_line(ci, r, [[0.7, 0.5], [0.9, 0.34], [0.9, 0.66], [0.7, 0.5]], c, w)
			_dot(ci, r, 0.36, 0.46, 0.035, c)
		"forage":   # a leaf
			_arc(ci, r, 0.5, 0.82, 0.48, PI * 1.28, PI * 1.72, c, w)
			_arc(ci, r, 0.5, 0.18, 0.48, PI * 0.28, PI * 0.72, c, w)
			_line(ci, r, [[0.2, 0.82], [0.8, 0.18]], c, w * 0.8)
		"pin":
			_arc(ci, r, 0.5, 0.36, 0.22, PI * 0.8, PI * 2.2, c, w)
			_line(ci, r, [[0.32, 0.5], [0.5, 0.88], [0.68, 0.5]], c, w)
			_dot(ci, r, 0.5, 0.36, 0.07, c)
		"close":
			_line(ci, r, [[0.26, 0.26], [0.74, 0.74]], c, w)
			_line(ci, r, [[0.74, 0.26], [0.26, 0.74]], c, w)
		"rename":   # a pencil
			_line(ci, r, [[0.2, 0.8], [0.24, 0.64], [0.68, 0.2], [0.8, 0.32], [0.36, 0.76], [0.2, 0.8]], c, w)
		"show":   # a target: look there
			_arc(ci, r, 0.5, 0.5, 0.26, 0.0, TAU, c, w)
			for d in [[0.5, 0.08, 0.5, 0.22], [0.5, 0.78, 0.5, 0.92], [0.08, 0.5, 0.22, 0.5], [0.78, 0.5, 0.92, 0.5]]:
				_line(ci, r, [[d[0], d[1]], [d[2], d[3]]], c, w)
			_dot(ci, r, 0.5, 0.5, 0.05, c)
		"ledger":   # a ruled page: the ledger's columns
			_line(ci, r, [[0.18, 0.16], [0.82, 0.16], [0.82, 0.84], [0.18, 0.84]], c, w, true)
			for y in [0.36, 0.53, 0.70]:
				_line(ci, r, [[0.18, y], [0.82, y]], Color(c, c.a * 0.7), w * 0.8)
			_line(ci, r, [[0.42, 0.16], [0.42, 0.84]], Color(c, c.a * 0.7), w * 0.8)
		"follow":   # a five-pointed star
			var pts := []
			for i in 11:
				var a := -PI / 2.0 + i * PI / 5.0
				var rad := 0.38 if i % 2 == 0 else 0.16
				pts.append([0.5 + rad * cos(a), 0.54 + rad * sin(a)])
			_line(ci, r, pts, c, w)
		"followed":   # the star, filled
			var pts := []
			for i in 10:
				var a := -PI / 2.0 + i * PI / 5.0
				var rad := 0.38 if i % 2 == 0 else 0.16
				pts.append([0.5 + rad * cos(a), 0.54 + rad * sin(a)])
			_poly(ci, r, pts, c)
		"density":   # dots, thicker toward one corner
			for d in [[0.25, 0.75, 0.05], [0.45, 0.72, 0.06], [0.7, 0.7, 0.08], [0.32, 0.5, 0.05], [0.58, 0.48, 0.07],
					[0.78, 0.42, 0.09], [0.5, 0.26, 0.06], [0.74, 0.2, 0.08]]:
				_dot(ci, r, d[0], d[1], d[2], c)
		"borders":   # two lands sharing an edge
			_line(ci, r, [[0.14, 0.22], [0.48, 0.16], [0.56, 0.5], [0.44, 0.84], [0.16, 0.78]], c, w, true)
			_line(ci, r, [[0.56, 0.5], [0.86, 0.3], [0.86, 0.72], [0.44, 0.84]], Color(c, c.a * 0.7), w)
		"capability":   # a kiln: a dome with a glowing mouth
			_arc(ci, r, 0.5, 0.7, 0.32, PI, TAU, c, w)
			_line(ci, r, [[0.16, 0.7], [0.84, 0.7]], c, w)
			_dot(ci, r, 0.5, 0.6, 0.07, c)
			_line(ci, r, [[0.5, 0.36], [0.5, 0.16]], Color(c, c.a * 0.6), w * 0.8)
		"layers":
			_line(ci, r, [[0.5, 0.2], [0.86, 0.38], [0.5, 0.56], [0.14, 0.38]], c, w, true)
			_line(ci, r, [[0.14, 0.56], [0.5, 0.74], [0.86, 0.56]], c, w)
		"split":   # one line that forks
			_line(ci, r, [[0.5, 0.88], [0.5, 0.52], [0.22, 0.16]], c, w)
			_line(ci, r, [[0.5, 0.52], [0.78, 0.16]], c, w)
		"life":
			_arc(ci, r, 0.5, 0.5, 0.18, 0.0, TAU, c, w)
			_arc(ci, r, 0.5, 0.5, 0.34, 0.0, TAU, Color(c, c.a * 0.5), w)
		"orbit":
			_dot(ci, r, 0.5, 0.5, 0.09, c)
			ci.draw_set_transform(_p(r, 0.5, 0.5), -0.4, Vector2(1.0, 0.55))
			ci.draw_arc(Vector2.ZERO, 0.38 * s, 0.0, TAU, 32, c, w / 0.75, true)
			ci.draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
			_dot(ci, r, 0.82, 0.34, 0.05, c)
		"sculpt":   # a hand trowel over a ridge
			_line(ci, r, [[0.1, 0.84], [0.34, 0.54], [0.5, 0.7], [0.62, 0.6], [0.9, 0.84]], c, w)
			_line(ci, r, [[0.56, 0.42], [0.82, 0.16]], c, w * 1.2)
		"spring":   # Powers That Grow: water welling up out of the ground, running off
			_line(ci, r, [[0.1, 0.62], [0.9, 0.62]], c, w)
			_line(ci, r, [[0.5, 0.62], [0.5, 0.3]], c, w)
			_arc(ci, r, 0.4, 0.3, 0.1, PI * 1.0, PI * 2.0, c, w * 0.8)
			_arc(ci, r, 0.6, 0.3, 0.1, PI * 1.0, PI * 2.0, c, w * 0.8)
			_line(ci, r, [[0.5, 0.62], [0.62, 0.74], [0.56, 0.86], [0.7, 0.92]], c, w * 0.8)
		"pass":   # a notch between two peaks, a path through it
			_line(ci, r, [[0.08, 0.84], [0.3, 0.24], [0.44, 0.56], [0.56, 0.56], [0.7, 0.24], [0.92, 0.84]], c, w)
			_line(ci, r, [[0.5, 0.56], [0.46, 0.7], [0.54, 0.78], [0.5, 0.9]], Color(c, c.a * 0.7), w * 0.8)
		"plague":   # a sickness carried between places: three dots joined
			_dot(ci, r, 0.28, 0.7, 0.09, c)
			_dot(ci, r, 0.72, 0.66, 0.07, c)
			_dot(ci, r, 0.52, 0.26, 0.11, c)
			_line(ci, r, [[0.32, 0.62], [0.48, 0.34]], Color(c, c.a * 0.6), w * 0.7)
			_line(ci, r, [[0.56, 0.34], [0.69, 0.59]], Color(c, c.a * 0.6), w * 0.7)
		"blight":   # an ear of grain bent over, its grains spotted
			_line(ci, r, [[0.4, 0.9], [0.44, 0.5], [0.58, 0.26], [0.78, 0.2]], c, w)
			for p in [[0.5, 0.42], [0.6, 0.3], [0.72, 0.26]]:
				_dot(ci, r, p[0], p[1] + 0.06, 0.05, c)
			_line(ci, r, [[0.44, 0.6], [0.28, 0.5]], c, w * 0.8)
		"sprout":   # a seed on the wind, coming down to sprout: two leaves on a stem
			_line(ci, r, [[0.08, 0.3], [0.3, 0.2], [0.5, 0.26]], Color(c, c.a * 0.6), w * 0.7)
			_dot(ci, r, 0.58, 0.3, 0.05, c)
			_line(ci, r, [[0.5, 0.92], [0.5, 0.56]], c, w)
			_arc(ci, r, 0.38, 0.6, 0.12, PI * 1.1, PI * 1.9, c, w * 0.9)
			_arc(ci, r, 0.62, 0.52, 0.12, PI * 1.1, PI * 1.9, c, w * 0.9)
		"acts":   # a comet
			_dot(ci, r, 0.7, 0.3, 0.1, c)
			_line(ci, r, [[0.62, 0.38], [0.18, 0.82]], c, w)
			_line(ci, r, [[0.56, 0.28], [0.22, 0.6]], Color(c, c.a * 0.6), w * 0.8)
			_line(ci, r, [[0.72, 0.44], [0.4, 0.78]], Color(c, c.a * 0.6), w * 0.8)
		"gauge":
			_arc(ci, r, 0.5, 0.62, 0.36, PI, TAU, c, w)
			_line(ci, r, [[0.5, 0.62], [0.68, 0.36]], c, w)
		"moon":
			_arc(ci, r, 0.5, 0.5, 0.34, PI * 0.35, PI * 1.65, c, w)
			_arc(ci, r, 0.64, 0.5, 0.26, PI * 0.62, PI * 1.38, c, w)
		# Knowledge travels: practices, beliefs and how a people decides.
		"granary":   # a store on legs, its roof pitched
			_line(ci, r, [[0.24, 0.62], [0.24, 0.38], [0.5, 0.16], [0.76, 0.38], [0.76, 0.62], [0.24, 0.62]], c, w)
			_line(ci, r, [[0.3, 0.62], [0.3, 0.88]], c, w)
			_line(ci, r, [[0.7, 0.62], [0.7, 0.88]], c, w)
			_line(ci, r, [[0.2, 0.76], [0.4, 0.76]], c, w * 0.8)
			_line(ci, r, [[0.6, 0.76], [0.8, 0.76]], c, w * 0.8)
		"canal":   # a straight cut led off a winding river
			var pts3: Array = []
			for i in 9:
				pts3.append([0.18 + 0.08 * sin(i * 1.1), 0.12 + 0.76 * i / 8.0])
			_line(ci, r, pts3, c, w)
			_line(ci, r, [[0.22, 0.44], [0.86, 0.44]], c, w)
			_line(ci, r, [[0.22, 0.58], [0.86, 0.58]], c, w)
			_line(ci, r, [[0.56, 0.44], [0.56, 0.82]], c, w * 0.7)
			_line(ci, r, [[0.66, 0.58], [0.66, 0.82]], c, w * 0.7)
		"plough":   # a beam, the share in the ground, a handle
			_line(ci, r, [[0.12, 0.36], [0.6, 0.62]], c, w)
			_line(ci, r, [[0.56, 0.6], [0.66, 0.8], [0.84, 0.8]], c, w)
			_line(ci, r, [[0.6, 0.62], [0.82, 0.24]], c, w)
			_line(ci, r, [[0.12, 0.88], [0.88, 0.88]], c, w * 0.7)
		"palisade":   # sharpened stakes
			for x in [0.22, 0.4, 0.58, 0.76]:
				_line(ci, r, [[x - 0.06, 0.86], [x - 0.06, 0.3], [x, 0.14], [x + 0.06, 0.3], [x + 0.06, 0.86]], c, w)
			_line(ci, r, [[0.12, 0.6], [0.88, 0.6]], c, w * 0.8)
		"rack":   # a frame hung with fish
			_line(ci, r, [[0.14, 0.88], [0.24, 0.22], [0.34, 0.88]], c, w)
			_line(ci, r, [[0.66, 0.88], [0.76, 0.22], [0.86, 0.88]], c, w)
			_line(ci, r, [[0.18, 0.26], [0.82, 0.26]], c, w)
			for x in [0.38, 0.5, 0.62]:
				_line(ci, r, [[x, 0.26], [x - 0.04, 0.4], [x, 0.58], [x + 0.04, 0.4], [x, 0.26]], c, w * 0.8)
		"belief":   # a standing stone with a mark
			_line(ci, r, [[0.34, 0.88], [0.3, 0.3], [0.5, 0.12], [0.7, 0.3], [0.66, 0.88]], c, w)
			_arc(ci, r, 0.5, 0.46, 0.1, 0.0, TAU, c, w * 0.8)
			_line(ci, r, [[0.14, 0.88], [0.86, 0.88]], c, w)
		"chief":   # a headdress: a band with three points
			_line(ci, r, [[0.2, 0.72], [0.2, 0.34], [0.35, 0.54], [0.5, 0.18], [0.65, 0.54], [0.8, 0.34], [0.8, 0.72], [0.2, 0.72]], c, w)
			_line(ci, r, [[0.2, 0.84], [0.8, 0.84]], c, w)
		"council":   # seats in a ring about a fire
			for i in 5:
				var a := TAU * i / 5.0 - PI * 0.5
				_dot(ci, r, 0.5 + 0.34 * cos(a), 0.5 + 0.34 * sin(a), 0.075, c)
			_line(ci, r, [[0.5, 0.36], [0.6, 0.56], [0.5, 0.64], [0.4, 0.56], [0.5, 0.36]], c, w * 0.8)
		"bands":   # three figures apart: no one rules
			for x in [0.2, 0.5, 0.8]:
				_arc(ci, r, x, 0.4, 0.07, 0.0, TAU, c, w)
				_line(ci, r, [[x, 0.48], [x, 0.78]], c, w)
		"speech":   # two bubbles, one inside the other's reach
			_line(ci, r, [[0.1, 0.18], [0.56, 0.18], [0.56, 0.5], [0.24, 0.5], [0.16, 0.62], [0.18, 0.5], [0.1, 0.5], [0.1, 0.18]], c, w)
			_line(ci, r, [[0.44, 0.58], [0.9, 0.58], [0.9, 0.82], [0.84, 0.82], [0.86, 0.92], [0.76, 0.82], [0.44, 0.82], [0.44, 0.58]], c, w)
		_:
			_dot(ci, r, 0.5, 0.5, 0.2, c)


# Sprint 9: a button that floats over the land on its own needs a solid
# background to read on bright ground: smoked obsidian with antique gold trim.
static func solid(b: Button) -> Button:
	var base := StyleBoxFlat.new()
	base.bg_color = UiTheme.PANEL
	base.border_color = UiTheme.LINE_STRONG
	base.set_border_width_all(1)
	base.set_corner_radius_all(5)
	base.set_content_margin_all(6)
	base.shadow_color = Color(0.0, 0.0, 0.0, 0.36)
	base.shadow_size = 4
	var hover: StyleBoxFlat = base.duplicate()
	hover.bg_color = Color(0.12, 0.095, 0.068, 0.96)
	hover.border_color = Color(UiTheme.ACCENT, 0.72)
	var on: StyleBoxFlat = base.duplicate()
	on.bg_color = Color(0.18, 0.14, 0.085, 0.97)
	on.border_color = Color(UiTheme.GOLD_BRIGHT, 0.88)
	for st in ["normal", "focus", "disabled"]:
		b.add_theme_stylebox_override(st, base)
	b.add_theme_stylebox_override("hover", hover)
	b.add_theme_stylebox_override("pressed", on)
	b.add_theme_stylebox_override("hover_pressed", on)
	return b
