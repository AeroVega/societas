# A Ledger for a Growing World: one table of the ledger. Draws only the rows
# on screen, fills the available width, shows strong sort cues, scales cleanly
# with Text size, and (for Timeline) expands any row inline with full wrapped
# text and a separate "Go to map" button.
class_name LedgerTable
extends Control

signal row_pressed(row: int)
signal row_followed(row: int)
signal row_visit(row: int)

const STAR_W := 28.0
const CHEVRON_W := 24.0

# Each column: {title, width, text: Callable(row) -> String, key: Callable(row) -> float or String,
# right: bool (numbers), expand: bool (takes extra width), colour: Callable(row) -> Color (optional),
# swatch: Callable(row) -> Color (optional), tip: String}.
var columns: Array = []
var follow_star := false
var expandable := false
var is_followed := func(_row: int) -> bool: return false
var name_of := func(_row: int) -> String: return ""   # what the filter matches
var detail_of := func(_row: int) -> Dictionary: return {}  # {title, text, cause, next, can_visit}
var sort_column := 1
var sort_down := true
var filter_text := ""
var order := PackedInt32Array()   # the rows shown, in their order
var count := 0
var expanded := {}                # row index -> true
var _scroll := 0.0
var _hover := -1
var _hover_col := -1
var _hover_visit := -1
var _visit_rects := {}            # row index -> Rect2 (in local coords)
var _bar: VScrollBar


func _ready() -> void:
	clip_contents = true
	mouse_filter = Control.MOUSE_FILTER_STOP
	focus_mode = Control.FOCUS_NONE
	_bar = VScrollBar.new()
	_bar.set_anchors_and_offsets_preset(Control.PRESET_RIGHT_WIDE)
	_bar.offset_left = -14
	_bar.offset_top = _head_h()
	add_child(_bar)
	_bar.value_changed.connect(func(v: float):
		_scroll = v
		queue_redraw())
	mouse_exited.connect(func():
		_hover = -1
		_hover_col = -1
		_hover_visit = -1
		mouse_default_cursor_shape = Control.CURSOR_ARROW
		queue_redraw())
	resized.connect(_fit_bar)


func _row_h() -> float:
	return roundf(30.0 * ShellTheme.text_scale)


func _head_h() -> float:
	return roundf(36.0 * ShellTheme.text_scale)


func set_rows(n: int) -> void:
	count = n
	_resort()


func set_columns(cols: Array, star: bool, default_sort: int, can_expand := false) -> void:
	columns = cols
	follow_star = star
	expandable = can_expand
	expanded.clear()
	sort_column = default_sort
	sort_down = true
	_scroll = 0.0
	count = 0
	if _bar:
		_bar.offset_top = _head_h()
	_resort()


func set_filter(text: String) -> void:
	filter_text = text.strip_edges().to_lower()
	_scroll = 0.0
	_resort()


func toggle_expand(row: int) -> void:
	if not expandable:
		return
	if expanded.has(row):
		expanded.erase(row)
	else:
		expanded[row] = true
	_fit_bar()
	queue_redraw()


func _resort() -> void:
	var keep := PackedInt32Array()
	for r in count:
		if filter_text == "" or String(name_of.call(r)).to_lower().contains(filter_text):
			keep.append(r)
	if sort_column >= 0 and sort_column < columns.size() and keep.size() > 1:
		var key: Callable = columns[sort_column].key
		var first = key.call(keep[0])
		if first is String:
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


func _table_w() -> float:
	return size.x - (14.0 if _bar and _bar.visible else 0.0)


func _x0() -> float:
	if follow_star:
		return STAR_W
	if expandable:
		return CHEVRON_W
	return 8.0


# Word-wrap a paragraph into display lines fitting `max_w`.
static func _wrap_lines(font: Font, text: String, fs: int, max_w: float) -> PackedStringArray:
	var out := PackedStringArray()
	if text.strip_edges() == "":
		return out
	var room := maxf(max_w, 80.0)
	for para in text.split("\n"):
		var words := para.split(" ", false)
		if words.is_empty():
			continue
		var line := words[0]
		for i in range(1, words.size()):
			var test := line + " " + words[i]
			if font.get_string_size(test, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x <= room:
				line = test
			else:
				out.append(line)
				line = words[i]
		out.append(line)
	return out


func _detail_layout(row: int, width: float) -> Dictionary:
	var d: Dictionary = detail_of.call(row)
	if d.is_empty():
		return {"height": 0.0, "lines": [], "can_visit": false}
	var font := get_theme_default_font()
	var bold := ShellTheme.bold()
	var fs_title := ShellTheme.px(ShellTheme.BODY)
	var fs_body := ShellTheme.px(ShellTheme.SMALL)
	var line_h := float(fs_body) + 6.0
	var title_h := float(fs_title) + 6.0
	var text_w := maxf(width - _x0() - 42.0, 180.0)
	var blocks := []
	var h := 14.0
	var title := String(d.get("title", "")).strip_edges()
	if title != "":
		var tl := _wrap_lines(bold, title, fs_title, text_w)
		blocks.append({"font": bold, "fs": fs_title, "lh": title_h, "colour": ShellTheme.TEXT, "lines": tl})
		h += tl.size() * title_h + 4.0
	var body := String(d.get("text", "")).strip_edges()
	if body != "":
		var bl := _wrap_lines(font, body, fs_body, text_w)
		blocks.append({"font": font, "fs": fs_body, "lh": line_h, "colour": ShellTheme.TEXT, "lines": bl})
		h += bl.size() * line_h + 4.0
	var cause := String(d.get("cause", "")).strip_edges()
	if cause != "":
		var cl := _wrap_lines(font, "Why: " + cause, fs_body, text_w)
		blocks.append({"font": font, "fs": fs_body, "lh": line_h, "colour": ShellTheme.MUTED, "lines": cl})
		h += cl.size() * line_h + 4.0
	var nxt := String(d.get("next", "")).strip_edges()
	if nxt != "":
		var nl := _wrap_lines(font, "What followed: " + nxt, fs_body, text_w)
		blocks.append({"font": font, "fs": fs_body, "lh": line_h, "colour": ShellTheme.MUTED, "lines": nl})
		h += nl.size() * line_h + 4.0
	var can_visit := bool(d.get("can_visit", false))
	if can_visit:
		h += roundf(34.0 * ShellTheme.text_scale) + 8.0
	h += 10.0
	return {"height": h, "blocks": blocks, "can_visit": can_visit}


func _item_height(i: int, width: float) -> float:
	var rh := _row_h()
	if not expandable or expanded.is_empty():
		return rh
	var r := order[i]
	if not expanded.has(r):
		return rh
	return rh + float(_detail_layout(r, width)["height"])


func _total_height() -> float:
	var rh := _row_h()
	if not expandable or expanded.is_empty():
		return order.size() * rh
	var w := maxf(size.x - 14.0, 200.0)
	var total := 0.0
	for i in order.size():
		total += _item_height(i, w)
	return total


func _fit_bar() -> void:
	if _bar == null:
		return
	var hh := _head_h()
	_bar.offset_top = hh
	var view := maxf(size.y - hh, 1.0)
	var total := _total_height()
	_bar.max_value = total
	_bar.page = view
	_bar.visible = total > view + 0.5
	_scroll = clampf(_scroll, 0.0, maxf(total - view, 0.0))
	_bar.set_value_no_signal(_scroll)


func _row_at(p: Vector2) -> int:
	var hh := _head_h()
	if p.y < hh:
		return -1
	var target := p.y - hh + _scroll
	if not expandable or expanded.is_empty():
		var i := int(floor(target / _row_h()))
		return i if i >= 0 and i < order.size() else -1
	var w := _table_w()
	var y := 0.0
	for i in order.size():
		var ih := _item_height(i, w)
		if target >= y and target < y + ih:
			return i
		y += ih
	return -1


func _gui_input(event: InputEvent) -> void:
	var hh := _head_h()
	if event is InputEventMouseMotion:
		var old_h := _hover
		var old_c := _hover_col
		var old_v := _hover_visit
		_hover_col = _column_at(event.position.x) if event.position.y < hh else -1
		_hover = _row_at(event.position) if event.position.y >= hh else -1
		_hover_visit = -1
		for r in _visit_rects:
			if (_visit_rects[r] as Rect2).has_point(event.position):
				_hover_visit = int(r)
				break
		mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND if (_hover_col >= 0 or _hover >= 0 or _hover_visit >= 0) else Control.CURSOR_ARROW
		if _hover != old_h or _hover_col != old_c or _hover_visit != old_v:
			queue_redraw()
		tooltip_text = _tip_at(event.position)
	elif event is InputEventMouseButton and event.pressed:
		match event.button_index:
			MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN:
				_scroll += _row_h() * 3.0 * (1.0 if event.button_index == MOUSE_BUTTON_WHEEL_DOWN else -1.0)
				_fit_bar()
				queue_redraw()
				accept_event()
			MOUSE_BUTTON_LEFT:
				accept_event()
				if event.position.y < hh:
					var c := _column_at(event.position.x)
					if c >= 0:
						if c == sort_column:
							sort_down = not sort_down
						else:
							sort_column = c
							sort_down = not (columns[c].key.call(order[0] if order.size() > 0 else 0) is String)
						_resort()
					return
				# Check "Go to map" button inside any expanded row first.
				for r in _visit_rects:
					if (_visit_rects[r] as Rect2).has_point(event.position):
						row_visit.emit(int(r))
						return
				var i := _row_at(event.position)
				if i < 0:
					return
				var row_id := order[i]
				if follow_star and event.position.x < STAR_W:
					row_followed.emit(row_id)
				elif expandable:
					toggle_expand(row_id)
				else:
					row_pressed.emit(row_id)


func _column_at(x: float) -> int:
	var at := _x0()
	for c in columns.size():
		var cw := _w(c)
		if x >= at and x < at + cw:
			return c
		at += cw
	return -1


func _tip_at(p: Vector2) -> String:
	var hh := _head_h()
	if p.y < hh:
		var c := _column_at(p.x)
		if c < 0:
			return ""
		var tip := String(columns[c].get("tip", ""))
		var cue := "Sorted %s — click to reverse" % ("descending" if sort_down else "ascending") if c == sort_column else "Click to sort by %s" % String(columns[c].title)
		return (tip + "\n" + cue) if tip != "" else cue
	if _hover_visit >= 0:
		return "Close the ledger and fly to this place on the map"
	if follow_star and p.x < STAR_W and _row_at(p) >= 0:
		return "Follow or stop following: followed places and peoples stay in the list on the left"
	if expandable and _row_at(p) >= 0:
		var r := order[_row_at(p)]
		return "Click to collapse" if expanded.has(r) else "Click to read the full entry in place"
	return ""


func _draw() -> void:
	_visit_rects.clear()
	var font := get_theme_default_font()
	var bold := ShellTheme.bold()
	var head_font := ShellTheme.heading_font()
	var fs := ShellTheme.px(ShellTheme.BODY)
	var fs_head := ShellTheme.px(ShellTheme.SMALL)
	var rh := _row_h()
	var hh := _head_h()
	var w := _table_w()

	# Header background: smoked warm gold wash.
	draw_rect(Rect2(0, 0, w, hh), Color(UiTheme.ACCENT, 0.08))
	var x := _x0()
	for c in columns.size():
		var col: Dictionary = columns[c]
		var cw := _w(c)
		var is_sort := c == sort_column
		var is_hov := c == _hover_col
		if is_sort:
			draw_rect(Rect2(x - 4.0, 0, cw, hh), Color(UiTheme.ACCENT, 0.16))
			draw_rect(Rect2(x - 4.0, hh - 2.5, cw, 2.5), UiTheme.GOLD_BRIGHT)
		elif is_hov:
			draw_rect(Rect2(x - 4.0, 0, cw, hh), Color(UiTheme.ACCENT, 0.08))
		var title := String(col.title)
		var colour := ShellTheme.GOLD_TITLE if is_sort else (ShellTheme.GOLD_SOFT if is_hov else ShellTheme.MUTED)
		var right: bool = col.get("right", false)
		var arrow_space := 16.0 if is_sort else 0.0
		_text(head_font, Vector2(x, hh * 0.5), title, cw - arrow_space, fs_head, colour, right)
		if is_sort:
			var tw := head_font.get_string_size(title, HORIZONTAL_ALIGNMENT_LEFT, -1, fs_head).x
			var ax := (x + cw - 12.0) if right else minf(x + tw + 8.0, x + cw - 12.0)
			var ay := hh * 0.5
			var tri := PackedVector2Array([Vector2(ax - 4.5, ay - 2.5), Vector2(ax + 4.5, ay - 2.5), Vector2(ax, ay + 3.5)]) if sort_down \
				else PackedVector2Array([Vector2(ax - 4.5, ay + 3.0), Vector2(ax + 4.5, ay + 3.0), Vector2(ax, ay - 3.0)])
			draw_colored_polygon(tri, UiTheme.GOLD_BRIGHT)
		x += cw
	draw_line(Vector2(0, hh), Vector2(w, hh), Color(UiTheme.ACCENT, 0.34), 1.0)

	if order.is_empty():
		_text(font, Vector2(12, hh + rh), "Nothing here yet." if filter_text == "" else "No match for \"%s\"." % filter_text,
			w, fs, ShellTheme.MUTED, false)
		return

	var y_doc := 0.0
	for i in order.size():
		var r := order[i]
		var ih := _item_height(i, w)
		var y := hh + y_doc - _scroll
		y_doc += ih
		if y + ih < hh:
			continue
		if y > size.y:
			break
		var is_exp := expandable and expanded.has(r)
		if i % 2 == 1:
			draw_rect(Rect2(0, y, w, rh), Color(UiTheme.ACCENT, 0.032))
		if i == _hover or is_exp:
			draw_rect(Rect2(0, y, w, rh), Color(UiTheme.ACCENT, 0.15 if is_exp else 0.10))
		if follow_star:
			var on: bool = is_followed.call(r)
			UiIcons.draw(self, "followed" if on else "follow", Rect2(6, y + (rh - 16.0) * 0.5, 16, 16),
				UiTheme.ACCENT if on else Color(UiTheme.MUTED, 0.65 if i == _hover else 0.35))
		elif expandable:
			var cx := 11.0
			var cy := y + rh * 0.5
			var chev := PackedVector2Array([Vector2(cx - 4, cy - 2.5), Vector2(cx + 4, cy - 2.5), Vector2(cx, cy + 3.5)]) if is_exp \
				else PackedVector2Array([Vector2(cx - 2.5, cy - 4.5), Vector2(cx - 2.5, cy + 4.5), Vector2(cx + 3.5, cy)])
			draw_colored_polygon(chev, UiTheme.ACCENT if is_exp else ShellTheme.MUTED)
		x = _x0()
		for c in columns.size():
			var col: Dictionary = columns[c]
			var cw := _w(c)
			var colour := UiTheme.TEXT
			if col.has("colour"):
				colour = col.colour.call(r)
			if col.has("swatch"):
				draw_rect(Rect2(x, y + (rh - 12.0) * 0.5, 12, 12), col.swatch.call(r))
				_text(font, Vector2(x + 18, y + rh * 0.5), String(col.text.call(r)), cw - 18, fs, colour, false)
			else:
				_text(font, Vector2(x, y + rh * 0.5), String(col.text.call(r)), cw, fs, colour, col.get("right", false))
			x += cw

		# Inline expanded detail card (Timeline).
		if is_exp:
			var lay := _detail_layout(r, w)
			var dh := float(lay["height"])
			var card := Rect2(0, y + rh, w, dh)
			draw_rect(card, Color(0.085, 0.068, 0.052, 0.97))
			draw_rect(Rect2(4, y + rh + 4, 3, dh - 8), UiTheme.ACCENT)
			draw_line(Vector2(0, card.end.y - 1.0), Vector2(w, card.end.y - 1.0), UiTheme.LINE_FAINT)
			var dy := y + rh + 14.0
			var dx := _x0() + 8.0
			for blk in lay["blocks"]:
				var bf: Font = blk["font"]
				var bfs: int = blk["fs"]
				var blh: float = blk["lh"]
				var bcol: Color = blk["colour"]
				for line in blk["lines"]:
					draw_string(bf, Vector2(dx, dy + bf.get_ascent(bfs)), String(line), HORIZONTAL_ALIGNMENT_LEFT, -1, bfs, bcol)
					dy += blh
				dy += 4.0
			if lay["can_visit"]:
				var btn_h := roundf(32.0 * ShellTheme.text_scale)
				var btn_fs := ShellTheme.px(ShellTheme.SMALL)
				var btn_lbl := "Go to map"
				var btn_w := bold.get_string_size(btn_lbl, HORIZONTAL_ALIGNMENT_LEFT, -1, btn_fs).x + 28.0
				var brect := Rect2(dx, dy + 2.0, btn_w, btn_h)
				var hot := _hover_visit == r
				draw_rect(brect, UiTheme.ACCENT.lightened(0.12) if hot else UiTheme.ACCENT)
				var by := brect.position.y + btn_h * 0.5 + (bold.get_ascent(btn_fs) - bold.get_descent(btn_fs)) * 0.5
				draw_string(bold, Vector2(brect.position.x + 14.0, by), btn_lbl, HORIZONTAL_ALIGNMENT_LEFT, -1, btn_fs, ShellTheme.INK)
				_visit_rects[r] = brect


# Column drawn width: shrinks proportionally when cramped, and expands across
# the empty right-hand space on wide screens (giving text columns more room).
func _w(index: int) -> float:
	if index < 0 or index >= columns.size():
		return 0.0
	var want := 0.0
	var extra_weight := 0.0
	for c in columns:
		want += float(c.width)
		var is_text: bool = bool(c.get("expand", not bool(c.get("right", false))))
		extra_weight += float(c.width) * (2.0 if is_text else 0.5)
	var room := maxf(size.x - _x0() - (16.0 if _bar and _bar.visible else 4.0), 100.0)
	var col: Dictionary = columns[index]
	var base := float(col.width)
	if want <= 0.0:
		return base
	if room <= want:
		return base * (room / want)
	var extra := room - want
	var is_text: bool = bool(col.get("expand", not bool(col.get("right", false))))
	var share := (base * (2.0 if is_text else 0.5)) / maxf(extra_weight, 1.0)
	return base + extra * share


func _text(font: Font, at: Vector2, text: String, width: float, fs: int, colour: Color, right: bool) -> void:
	var pad := 10.0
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
