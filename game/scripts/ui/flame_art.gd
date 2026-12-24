# A little night scene. The same flame marks the bearer in the landscape.
extends Control

var _f := {}
var _choosing := true
var _t := 0.0


func _init() -> void:
	custom_minimum_size = Vector2(304, 92)
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func update_fire(fire: Dictionary, choosing: bool) -> void:
	_f = fire
	_choosing = choosing
	queue_redraw()


func _process(_delta: float) -> void:
	if not is_visible_in_tree() or UiMotion.reduced():
		return
	var t := floorf(Time.get_ticks_msec() / 50.0) * 0.05
	if _t != t:
		_t = t
		queue_redraw()


static func paint_flame(c: Control, at: Vector2, s: float, t: float) -> void:
	for i in 6:
		c.draw_circle(at - Vector2(0, 12 * s), (38 - i * 5) * s, Color(1, 0.36, 0.08, 0.075))
	for layer in 3:
		var a := s * (1.0 - layer * 0.27)
		var sway := sin(t * 5 + layer) * 3
		var points := PackedVector2Array()
		for pt in [Vector2(-3, 0), Vector2(-9, -5), Vector2(-10, -12), Vector2(-6, -21),
				Vector2(-5, -14), Vector2(-2, -21), Vector2(-3 + sway, -34),
				Vector2(5 + sway, -23), Vector2(6, -14), Vector2(10, -18),
				Vector2(11, -8), Vector2(8, -3), Vector2(3, 0)]:
			points.append(at + a * pt)
		c.draw_colored_polygon(points, [Color("ff612e"), Color("ffb935"), Color("fff1ae")][layer])
	for i in 8:
		var f := fmod(t * 0.52 + 0.237 * i, 1.0)
		var v := Vector2(sin(5 * f + 2.6 * i) * (4 + 13 * f), -10 - f * 43)
		c.draw_circle(at + s * v, s * (1.5 - f), Color(1.0, 0.81, 0.43, 1.0 - f))


func _draw() -> void:
	if _f.is_empty():
		return
	var w := size.x
	for i in 16:
		draw_rect(Rect2(0, 5 * i, w, 5), Color("10162d").lerp(Color("aa5446"), pow(i / 15.0, 2)))
	for i in 42:
		draw_circle(Vector2(fmod(83.19 * i, w), fmod(i * 19.97, 51)), 0.55 + (i % 3) * 0.18, Color("a8b5cc"))
	draw_circle(Vector2(32, 22), 11, Color("ffe0a5"))
	draw_circle(Vector2(37, 18), 11, Color("161a2f"))
	for j in 3:
		var ridge := PackedVector2Array([Vector2(0, 80)])
		for i in 53:
			var x := w * i / 52.0
			var y := 48 + j * 12 + sin(i * 0.31 + j * 1.2) * 6 + sin(i * 0.85 + j) * 3
			ridge.append(Vector2(x, minf(y, 78)))
		ridge.append(Vector2(w, 80))
		draw_colored_polygon(ridge, [Color("47354b"), Color("29273d"), Color("101721")][j])
	for i in 11:
		var x := fmod(i * 29.9, 115.0)
		if absf(x - 72) < 24:
			continue
		var h := 9 + (i * 7 % 23)
		draw_colored_polygon(PackedVector2Array([Vector2(x - 6, 77), Vector2(x, 77 - h), Vector2(x + 6, 77)]), Color("101721"))
	draw_rect(Rect2(0, 75, w, 17), Color("101721"))
	for turn in [-1, 1]:
		draw_line(Vector2(57, 72 + turn * 4), Vector2(89, 72 - turn * 4), Color("b47954"), 4, true)
	paint_flame(self, Vector2(72, 70), 1.18, _t)
	var font := get_theme_default_font()
	var title := "One fire" if _choosing else "%s left" % ShellPage.seasons(_f.duration - _f.elapsed)
	var note := "One generation" if _choosing else "Year %d of 25   ·   %s" % [mini(25, 1 + floori(_f.elapsed / 4.0)), Part2Hud.count(_f.branches, "home")]
	if not _choosing and not _f.active:
		title = "The last ember"
		if _f.fed >= _f.goal and _f.elapsed == _f.duration and _f.shared >= _f.share_goal:
			title = "Shared fire   +%d mana" % _f.reward
	var trial: bool = not _choosing and _f.forecast >= 0 and _f.outcome < 0
	if trial:
		title = "The Third Path"
		note = "%d fed   ·   Goal %d   ·   %d left" % [_f.score, _f.forecast + 1, _f.horizon - _f.progress]
	draw_string(font, Vector2(112, 31), title, HORIZONTAL_ALIGNMENT_CENTER, w - 117, 16, Color("ffdd97"))
	draw_string(font, Vector2(112, 51), note, HORIZONTAL_ALIGNMENT_CENTER, w - 117, 13, Color.WHITE)
	if trial:
		var width: float = (w - 10) / _f.horizon
		for i in _f.horizon:
			var rect := Rect2(5 + i * width, 79, width - 4, 9)
			var hit: bool = (_f.meals & (1 << i)) != 0
			draw_rect(rect, Color("354558") if i >= _f.progress else (Color("7be1c8") if hit else Color("f3886d")))
			if i < _f.progress:
				var mid := rect.get_center()
				draw_line(mid - Vector2(4, 0), mid + Vector2(4, 0), Color("10202c"), 2)
				if hit:
					draw_line(mid - Vector2(0, 3), mid + Vector2(0, 3), Color("10202c"), 2)
	elif not _choosing:
		for i in 25:
			var n := clampi(_f.elapsed - i * 4, 0, 4)
			var rect := Rect2(5 + (w - 10) * i / 25, 82, (w - 10) / 25 - 2, 4)
			draw_rect(rect, Color("39434e"))
			rect.size.x *= n / 4.0
			draw_rect(rect, Color("ffbe61"))
