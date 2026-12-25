# Gold-leaf ornamentation and emblem-inspired motifs for the interface:
# subtle metallic sheen lines, recessed hairline inner frames, delicate corner
# brackets with orbital beads, celestial-arc dividers, and gilded control icons
# (slider orbs, checkboxes). All drawn procedurally so panels stay crisp at any
# scale without adding layout children or breaking PanelContainer margins.
class_name GildedOrnament
extends RefCounted

const GOLD := Color(0.95, 0.76, 0.39)
const GOLD_BRIGHT := Color(1.00, 0.90, 0.62)
const GOLD_DEEP := Color(0.62, 0.46, 0.19)
const BRONZE := Color(0.28, 0.21, 0.11)
const OBSIDIAN := Color(0.055, 0.044, 0.035)

static var _cache := {}


# Attaches a refined gold-leaf frame pass directly to a Control's draw signal.
# Kinds: "panel" (HUD overlays), "workspace" (right workspace), "dialog" (modals
# and ledger), "bar" (the full-width top bar), "card" (small inset card).
static func decorate(control: Control, kind := "panel") -> void:
	if control == null or control.has_meta("_gilded_frame"):
		return
	control.set_meta("_gilded_frame", kind)
	control.draw.connect(_draw_frame.bind(control, kind))
	control.queue_redraw()


static func _draw_frame(c: Control, kind: String) -> void:
	var s := c.size
	if s.x < 16.0 or s.y < 16.0:
		return
	match kind:
		"bar":
			_draw_bar(c, s)
		"dialog":
			_draw_box(c, s, 4.5, 15.0, 0.58, 0.24, true)
		"workspace":
			_draw_box(c, s, 4.0, 13.0, 0.50, 0.20, true)
		"card":
			_draw_box(c, s, 3.0, 8.0, 0.36, 0.12, false)
		_:
			_draw_box(c, s, 3.5, 10.0, 0.44, 0.16, false)


static func _draw_bar(c: Control, s: Vector2) -> void:
	var w := s.x
	var h := s.y
	# Subtle warm golden crest wash at the very top edge.
	c.draw_rect(Rect2(0.0, 0.0, w, 1.0), Color(GOLD, 0.14))
	# Recessed inner hairline just above the bottom trim.
	c.draw_line(Vector2(10.0, h - 4.0), Vector2(w - 10.0, h - 4.0), Color(GOLD, 0.12), 1.0)
	# Burnished gold-leaf bottom trim: deeper brass at the edges, bright gold sheen toward center.
	_h_sheen(c, 0.0, w, h - 1.0, 1.5, 0.34, 0.78)
	# Two tiny orbital dots flanking the centre of the bar's bottom trim.
	var cx := w * 0.5
	c.draw_circle(Vector2(cx, h - 1.5), 2.0, Color(GOLD_BRIGHT, 0.85), true, -1.0, true)
	c.draw_circle(Vector2(cx - 8.0, h - 1.5), 1.2, Color(GOLD, 0.55), true, -1.0, true)
	c.draw_circle(Vector2(cx + 8.0, h - 1.5), 1.2, Color(GOLD, 0.55), true, -1.0, true)


static func _draw_box(c: Control, s: Vector2, inset: float, arm: float, corner_a: float, inner_a: float, crown: bool) -> void:
	var w := s.x
	var h := s.y
	# Subtle warm gold-leaf top sheen along the upper border.
	if crown:
		c.draw_rect(Rect2(2.0, 1.0, maxf(w - 4.0, 0.0), minf(22.0, h * 0.25)), Color(GOLD, 0.032))
	_h_sheen(c, 6.0, w - 6.0, 1.0, 1.2, 0.20, 0.68 if crown else 0.48)
	_h_sheen(c, 10.0, w - 10.0, h - 1.0, 1.0, 0.10, 0.34 if crown else 0.22)

	# Recessed hairline inner frame.
	if w > inset * 4.0 and h > inset * 4.0:
		var ir := Rect2(inset, inset, w - inset * 2.0, h - inset * 2.0)
		c.draw_rect(ir, Color(GOLD, inner_a), false, 1.0)

	# Delicate mitered gold-leaf corner brackets with tiny orbital beads.
	var len_arm := minf(arm, minf(w, h) * 0.22)
	if len_arm < 5.0:
		return
	var col := Color(GOLD_BRIGHT, corner_a)
	var bead := Color(GOLD_BRIGHT, minf(corner_a + 0.22, 0.92))
	var pad := 1.5
	var corners := [
		[Vector2(pad, pad), Vector2(1.0, 0.0), Vector2(0.0, 1.0)],
		[Vector2(w - pad, pad), Vector2(-1.0, 0.0), Vector2(0.0, 1.0)],
		[Vector2(pad, h - pad), Vector2(1.0, 0.0), Vector2(0.0, -1.0)],
		[Vector2(w - pad, h - pad), Vector2(-1.0, 0.0), Vector2(0.0, -1.0)],
	]
	for corner in corners:
		var o: Vector2 = corner[0]
		var dx: Vector2 = corner[1]
		var dy: Vector2 = corner[2]
		c.draw_polyline(PackedVector2Array([o + dy * len_arm, o, o + dx * len_arm]), col, 1.5, true)
		c.draw_circle(o + (dx + dy) * (inset + 0.2), 1.45, bead, true, -1.0, true)


# Draws a horizontal metallic sheen rule made of tapered segments so it catches
# light like burnished gold leaf (deep antique brass at ends, bright gold near centre).
static func _h_sheen(c: Control, x0: float, x1: float, y: float, width: float, edge_a: float, mid_a: float) -> void:
	if x1 <= x0 + 2.0:
		return
	var segs := 16
	var dx := (x1 - x0) / float(segs)
	for i in segs:
		var t := (float(i) + 0.5) / float(segs)
		var peak := sin(t * PI)
		var col := GOLD_DEEP.lerp(GOLD_BRIGHT, pow(peak, 0.85))
		col.a = lerpf(edge_a, mid_a, peak)
		c.draw_line(Vector2(x0 + dx * i, y), Vector2(x0 + dx * (i + 1) + 0.5, y), col, width, true)


# A horizontal gold-leaf divider.
#   "arc": tapered rule with a tiny concentric celestial-arc & orb emblem motif at centre.
#   "rule": sleek tapered gold-leaf hairline with a small central diamond bead.
class Divider extends Control:
	var kind := "arc"

	func _init(k := "arc") -> void:
		kind = k
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		size_flags_horizontal = Control.SIZE_EXPAND_FILL
		custom_minimum_size = Vector2(0.0, 14.0 if k == "arc" else 5.0)

	func _draw() -> void:
		var w := size.x
		var h := size.y
		if w < 24.0:
			return
		var mid_y := h * 0.5 + (2.0 if kind == "arc" else 0.0)
		var cx := w * 0.5
		if kind == "arc":
			var gap := minf(24.0, w * 0.18)
			_draw_taper(0.0, cx - gap, mid_y)
			_draw_taper(w, cx + gap, mid_y)
			# Concentric miniature orbital arcs inspired by the Societas emblem.
			var center := Vector2(cx, mid_y + 2.0)
			draw_arc(center, 11.5, PI * 1.12, PI * 1.88, 24, Color(GOLD, 0.55), 1.15, true)
			draw_arc(center, 7.5, PI * 1.18, PI * 1.82, 20, Color(GOLD_BRIGHT, 0.72), 1.0, true)
			# Central gilded orb and tiny flanking orbital bead.
			draw_circle(Vector2(cx, mid_y - 0.5), 2.1, Color(GOLD_BRIGHT, 0.92), true, -1.0, true)
			var orb := center + Vector2(cos(PI * 1.32), sin(PI * 1.32)) * 11.5
			draw_circle(orb, 1.5, Color(GOLD_BRIGHT, 0.82), true, -1.0, true)
		else:
			var gap := minf(8.0, w * 0.08)
			_draw_taper(0.0, cx - gap, mid_y)
			_draw_taper(w, cx + gap, mid_y)
			var pts := PackedVector2Array([
				Vector2(cx, mid_y - 2.2), Vector2(cx + 3.0, mid_y),
				Vector2(cx, mid_y + 2.2), Vector2(cx - 3.0, mid_y),
			])
			draw_colored_polygon(pts, Color(GOLD, 0.55))

	func _draw_taper(from_x: float, to_x: float, y: float) -> void:
		var segs := 10
		for i in segs:
			var t0 := float(i) / float(segs)
			var t1 := float(i + 1) / float(segs)
			var tm := (t0 + t1) * 0.5
			var col := GOLD_DEEP.lerp(GOLD_BRIGHT, tm)
			col.a = lerpf(0.04, 0.54, pow(tm, 0.75))
			draw_line(Vector2(lerpf(from_x, to_x, t0), y), Vector2(lerpf(from_x, to_x, t1), y), col, 1.1, true)


static func divider(kind := "arc") -> Control:
	return Divider.new(kind)


# --- Procedural gilded widget icons -------------------------------------------------------------

# Sculpted burnished-gold celestial orb for HSlider grabbers.
static func slider_grabber(highlight := false, disabled := false) -> Texture2D:
	var key := "grab_%s_%s" % [str(highlight), str(disabled)]
	if _cache.has(key):
		return _cache[key]
	var sz := 16
	var img := Image.create_empty(sz, sz, false, Image.FORMAT_RGBA8)
	var center := Vector2(sz - 1, sz - 1) * 0.5
	var rad := 6.6
	for y in sz:
		for x in sz:
			var p := Vector2(x, y) - center
			var d := p.length()
			if d > rad + 1.0:
				continue
			var alpha := clampf(rad + 0.65 - d, 0.0, 1.0)
			if disabled:
				var col := Color(0.50, 0.42, 0.30, alpha * 0.65)
				img.set_pixel(x, y, col)
				continue
			var rim := smoothstep(rad - 1.5, rad - 0.1, d)
			# Fake sphere shading lit from upper-left like the emblem's golden orbs.
			var n := Vector2(p.x / rad, p.y / rad)
			var light := clampf(0.55 - n.x * 0.52 - n.y * 0.58, 0.0, 1.0)
			var spec := pow(clampf(1.0 - (n - Vector2(-0.32, -0.35)).length() * 1.45, 0.0, 1.0), 2.4)
			var base := GOLD_DEEP.lerp(GOLD, light).lerp(GOLD_BRIGHT, spec * (0.95 if highlight else 0.75))
			if highlight:
				base = base.lightened(0.10)
			base = base.lerp(Color(0.24, 0.16, 0.06), rim * 0.78)
			base.a = alpha
			img.set_pixel(x, y, base)
	var tex := ImageTexture.create_from_image(img)
	_cache[key] = tex
	return tex


# Gilded square checkbox icon (unchecked or checked with warm gold diamond & check).
static func checkbox_icon(checked: bool, disabled := false) -> Texture2D:
	var key := "chk_%s_%s" % [str(checked), str(disabled)]
	if _cache.has(key):
		return _cache[key]
	var sz := 16
	var img := Image.create_empty(sz, sz, false, Image.FORMAT_RGBA8)
	var a_mult := 0.42 if disabled else 1.0
	var fill := Color(0.04, 0.032, 0.025, 0.85 * a_mult)
	var rim := Color(GOLD if checked else GOLD_DEEP.lerp(GOLD, 0.55), (0.92 if checked else 0.68) * a_mult)
	for y in range(1, sz - 1):
		for x in range(1, sz - 1):
			var on_edge := x == 1 or x == sz - 2 or y == 1 or y == sz - 2
			# Slightly chamfered corners for a refined engraved look.
			if (x == 1 or x == sz - 2) and (y == 1 or y == sz - 2):
				img.set_pixel(x, y, Color(rim, rim.a * 0.35))
			else:
				img.set_pixel(x, y, rim if on_edge else fill)
	if checked:
		# Subtle golden inner glow + crisp gilded check mark.
		for y in range(3, sz - 3):
			for x in range(3, sz - 3):
				img.set_pixel(x, y, Color(GOLD, 0.18 * a_mult))
		var pts := [
			Vector2(4.0, 8.2), Vector2(6.8, 11.2), Vector2(12.2, 4.8)
		]
		for y in range(2, sz - 2):
			for x in range(2, sz - 2):
				var p := Vector2(x, y)
				var d := minf(_seg_dist(p, pts[0], pts[1]), _seg_dist(p, pts[1], pts[2]))
				if d < 1.35:
					var k := clampf(1.35 - d, 0.0, 1.0)
					var cur := img.get_pixel(x, y)
					var mark := Color(GOLD_BRIGHT, a_mult)
					img.set_pixel(x, y, cur.lerp(mark, k))
	var tex := ImageTexture.create_from_image(img)
	_cache[key] = tex
	return tex


static func _seg_dist(p: Vector2, a: Vector2, b: Vector2) -> float:
	var ab := b - a
	var l2 := ab.length_squared()
	if l2 < 1e-6:
		return p.distance_to(a)
	var t := clampf((p - a).dot(ab) / l2, 0.0, 1.0)
	return p.distance_to(a + ab * t)
