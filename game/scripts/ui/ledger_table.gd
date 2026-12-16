# A Ledger for a Growing World: one table of the ledger. It draws only the rows
# on screen, so a world of thousands of places costs the same as a village's
# few; it sorts by any column (click its heading, again to reverse) with the
# engine's own sort, and filters by a word. A row's click and its star are
# signals: the ledger decides where they lead.
class_name LedgerTable
extends Control

signal row_pressed(row: int)
signal row_followed(row: int)

const ROW_H := 24.0
const HEAD_H := 30.0
const STAR_W := 26.0

# Each column: {title, width, text: Callable(row) -> String, key: Callable(row) -> float or String,
# right: bool (numbers), colour: Callable(row) -> Color (optional), tip: String}.
var columns: Array = []
var follow_star := false
var is_followed := func(_row: int) -> bool: return false
var name_of := func(_row: int) -> String: return ""   # what the filter matches
var sort_column := 1
var sort_down := true
var filter_text := ""
var order := PackedInt32Array()   # the rows shown, in their order
var count := 0
var _scroll := 0.0
var _hover := -1
var _bar: VScrollBar


func _ready() -> void:
	clip_contents = true
	mouse_filter = Control.MOUSE_FILTER_STOP
	focus_mode = Control.FOCUS_NONE
	_bar = VScrollBar.new()
	_bar.set_anchors_and_offsets_preset(Control.PRESET_RIGHT_WIDE)
	_bar.offset_left = -12
	_bar.offset_top = HEAD_H
	add_child(_bar)
	_bar.value_changed.connect(func(v: float):
		_scroll = v
		queue_redraw())
	mouse_exited.connect(func():
		_hover = -1
		queue_redraw())
	resized.connect(_fit_bar)


# New rows (the same columns): filtered and sorted again, the scroll kept.
func set_rows(n: int) -> void:
	count = n
	_resort()


func set_columns(cols: Array, star: bool, default_sort: int) -> void:
	columns = cols
	follow_star = star
	sort_column = default_sort
	sort_down = true
	_scroll = 0.0
	count = 0  # the old rows belong to the old columns: set_rows gives the new count
	_resort()


func set_filter(text: String) -> void:
	filter_text = text.strip_edges().to_lower()
	_scroll = 0.0
	_resort()


func _resort() -> void:
	var keep := PackedInt32Array()
	for r in count:
		if filter_text == "" or String(name_of.call(r)).to_lower().contains(filter_text):
			keep.append(r)
	if sort_column >= 0 and sort_column < columns.size() and keep.size() > 1:
		var key: Callable = columns[sort_column].key
		var first = key.call(keep[0])
		if first is String:
			# Strings: sort "key\u0001index" natively, then read the index back.
			var words := PackedStringArray()
			for r in keep:
				words.append("%s\u0001%d" % [String(key.call(r)).to_lower(), r])
			words.sort()
			keep = PackedInt32Array()
			for w in words:
				keep.append(int(w.get_slice("\u0001", 1)))
			if sort_down:
				keep.reverse()
		else:
			# Numbers: (key, index) pairs sort natively, ties in row order.
			var pairs := []
			pairs.resize(keep.size())
			for i in keep.size():
				var k := float(key.call(keep[i]))
				pairs[i] = Vector2(-k if sort_down else k, keep[i])
			pairs.sort()
			for i in keep.size():
				keep[i] = int(pairs[i].y)
	order = keep
	_fit_bar()
	queue_redraw()


func _fit_bar() -> void:
	if _bar == null:
		return
	var view := maxf(size.y - HEAD_H, 1.0)
	_bar.max_value = order.size() * ROW_H
	_bar.page = view
	_bar.visible = order.size() * ROW_H > view
	_scroll = clampf(_scroll, 0.0, maxf(order.size() * ROW_H - view, 0.0))
	_bar.set_value_no_signal(_scroll)


func _x0() -> float:
	return STAR_W if follow_star else 6.0


func _gui_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		var row := _row_at(event.position)
		if row != _hover:
			_hover = row
			queue_redraw()
		tooltip_text = _tip_at(event.position)
	elif event is InputEventMouseButton and event.pressed:
		match event.button_index:
			MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN:
				_scroll += ROW_H * 3.0 * (1.0 if event.button_index == MOUSE_BUTTON_WHEEL_DOWN else -1.0)
				_fit_bar()
				queue_redraw()
				accept_event()
			MOUSE_BUTTON_LEFT:
				accept_event()
				if event.position.y < HEAD_H:
					var c := _column_at(event.position.x)
					if c >= 0:
						if c == sort_column:
							sort_down = not sort_down
						else:
							sort_column = c
							sort_down = not (columns[c].key.call(order[0] if order.size() > 0 else 0) is String)
						_resort()
					return
				var i := _row_at(event.position)
				if i < 0:
					return
				if follow_star and event.position.x < STAR_W:
					row_followed.emit(order[i])
				else:
					row_pressed.emit(order[i])


func _row_at(p: Vector2) -> int:
	if p.y < HEAD_H:
		return -1
	var i := int(floor((p.y - HEAD_H + _scroll) / ROW_H))
	return i if i >= 0 and i < order.size() else -1


func _column_at(x: float) -> int:
	var at := _x0()
	for c in columns.size():
		if x >= at and x < at + _w(columns[c]):
			return c
		at += _w(columns[c])
	return -1


func _tip_at(p: Vector2) -> String:
	if p.y < HEAD_H:
		var c := _column_at(p.x)
		return String(columns[c].get("tip", "")) + ("\nClick to sort" if c >= 0 else "") if c >= 0 else ""
	if follow_star and p.x < STAR_W and _row_at(p) >= 0:
		return "Follow or stop following: followed places and peoples stay in the list on the right"
	return ""


func _draw() -> void:
	var font := get_theme_default_font()
	var fs := UiTheme.FONT_SIZE - 1
	var w := size.x - (12.0 if _bar and _bar.visible else 0.0)
	# The headings.
	draw_rect(Rect2(0, 0, w, HEAD_H), Color(1, 1, 1, 0.05))
	var x := _x0()
	for c in columns.size():
		var col: Dictionary = columns[c]
		var cw := _w(col)
		var title := String(col.title)
		if c == sort_column:
			title += " ▼" if sort_down else " ▲"
		var colour := UiTheme.ACCENT if c == sort_column else UiTheme.MUTED
		_text(font, Vector2(x, HEAD_H * 0.5), title, cw, fs - 1, colour, col.get("right", false))
		x += cw
	draw_line(Vector2(0, HEAD_H), Vector2(w, HEAD_H), UiTheme.LINE)
	if order.is_empty():
		_text(font, Vector2(12, HEAD_H + ROW_H), "Nothing here yet." if filter_text == "" else "No match for \"%s\"." % filter_text,
			w, fs, UiTheme.MUTED, false)
		return
	var first := int(floor(_scroll / ROW_H))
	var last := mini(order.size(), first + int(ceil((size.y - HEAD_H) / ROW_H)) + 1)
	for i in range(first, last):
		var r := order[i]
		var y := HEAD_H + i * ROW_H - _scroll
		if i % 2 == 1:
			draw_rect(Rect2(0, y, w, ROW_H), Color(1, 1, 1, 0.025))
		if i == _hover:
			draw_rect(Rect2(0, y, w, ROW_H), Color(UiTheme.ACCENT, 0.12))
		if follow_star:
			var on: bool = is_followed.call(r)
			UiIcons.draw(self, "followed" if on else "follow", Rect2(5, y + 4, 16, 16),
				UiTheme.ACCENT if on else Color(UiTheme.MUTED, 0.6 if i == _hover else 0.35))
		x = _x0()
		for c in columns.size():
			var col: Dictionary = columns[c]
			var cw := _w(col)
			var colour := UiTheme.TEXT
			if col.has("colour"):
				colour = col.colour.call(r)
			if col.has("swatch"):
				draw_rect(Rect2(x, y + 7, 10, 10), col.swatch.call(r))
				_text(font, Vector2(x + 16, y + ROW_H * 0.5), String(col.text.call(r)), cw - 16, fs, colour, false)
			else:
				_text(font, Vector2(x, y + ROW_H * 0.5), String(col.text.call(r)), cw, fs, colour, col.get("right", false))
			x += cw


# A column's drawn width: the widths shrink together when the table is narrower than they ask.
func _w(col: Dictionary) -> float:
	var want := 0.0
	for c in columns:
		want += float(c.width)
	var room := size.x - _x0() - (14.0 if _bar and _bar.visible else 2.0)
	return float(col.width) * (minf(1.0, room / want) if want > 0.0 else 1.0)


# Text in a cell, clipped to its width (with an ellipsis), centred on the row.
func _text(font: Font, at: Vector2, text: String, width: float, fs: int, colour: Color, right: bool) -> void:
	var pad := 8.0
	var room := maxf(width - pad, 4.0)
	var t := text
	var tw := font.get_string_size(t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	if tw > room:
		while t.length() > 1 and font.get_string_size(t + "…", HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x > room:
			t = t.substr(0, t.length() - 1)
		t += "…"
		tw = font.get_string_size(t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	var x := at.x + (width - pad - tw if right else 0.0)
	var y := at.y + (font.get_ascent(fs) - font.get_descent(fs)) * 0.5
	draw_string(font, Vector2(x, y), t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, colour)
