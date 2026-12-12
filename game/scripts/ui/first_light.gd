# The title view. Paint the hills once per resize. Only embers and reflections
# need to move. Coordinates below are fractions of a 1600 x 900 composition.
extends Control

const Flame := preload("res://scripts/ui/flame_art.gd")
const INK := Color("090f1a")
const SUN := Vector2(350, 339)
const LAKE := 513.0
var _lights := Control.new()
var _time := 0.0


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_lights.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_lights.draw.connect(_glimmers)
	add_child(_lights)
	resized.connect(_resize)
	_resize()


func _resize() -> void:
	queue_redraw()
	_lights.queue_redraw()


func _process(delta: float) -> void:
	if UiMotion.reduced():
		return
	var frame := floori(_time * 20)
	_time += minf(0.1, delta)
	if floori(_time * 20) != frame:
		_lights.queue_redraw()


func _wash(y: float, end: float, a: Color, b: Color) -> void:
	draw_polygon(PackedVector2Array([Vector2(0, y), Vector2(1600, y), Vector2(1600, end), Vector2(0, end)]),
		PackedColorArray([a, a, b, b]))


func _draw() -> void:
	draw_set_transform(Vector2.ZERO, 0, size / Vector2(1600, 900))
	var rng := RandomNumberGenerator.new()
	rng.seed = 443
	_wash(0, 285, Color("060e20"), Color("26415e"))
	_wash(285, 415, Color("26415e"), Color("996066"))
	_wash(415, LAKE, Color("996066"), Color("f49c61"))
	for i in 1700:
		var pos := Vector2(rng.randf_range(0, 1600), rng.randf_range(0, 415))
		var bright := pow(rng.randf(), 5) * 0.88 + 0.12
		draw_circle(pos, 0.32 + bright, Color(1, 0.94, 0.8, bright * (1 - pos.y / 480)))
		if bright > 0.98:
			draw_circle(pos, 4, Color(0.68, 0.84, 1, 0.09))
	# Orbital arcs cross the sky behind the sun.
	for r in [247, 276, 428, 761, 1032]:
		draw_arc(SUN, r, -PI, 0.36, 160, Color(0.92, 0.79, 0.64, 0.14), 1, true)
	var moon := SUN + Vector2.from_angle(-0.27) * 1032
	draw_circle(moon, 12, Color("e4bd8c"))
	draw_circle(moon + Vector2(4, -3), 11.5, Color("0b1527"))
	for i in 50:
		draw_circle(SUN, 390 - 6 * i, Color(1, 0.56, 0.22, 0.005 + 0.00056 * i))
	draw_circle(SUN, 87, Color("ffda93"), true, -1, true)
	draw_circle(SUN, 81, Color("fff2c6"), true, -1, true)
	for i in 66:
		var p := Vector2(rng.randf_range(0, 1600), rng.randf_range(284, 440))
		draw_line(p, p + Vector2(rng.randf_range(12, 198), 0), Color(0.93, 0.73, 0.55, 0.18), rng.randf_range(0.8, 3.2))
	for j in 5:
		var ridge := PackedVector2Array([Vector2(0, LAKE)])
		var h := 0.0
		for i in 801:
			var x := i * 2.0
			h = 0.94 * h + rng.randf_range(-3, 3)
			var y := 359 + j * 36 + 29 * sin(i * 0.029 + j * 3.2) + 22 * sin(i * 0.056 - j * 3.9)
			y += h + sin(i * 0.22) * 4 - 0.00013 * pow(x - 805, 2) + 50 * exp(-pow((x - SUN.x) / 190, 2))
			ridge.append(Vector2(x, minf(y, LAKE - 1)))
		ridge.append(Vector2(1600, LAKE))
		draw_colored_polygon(ridge, [Color("985960"), Color("70465a"), Color("493852"), Color("2c2b43"), Color("1a2333")][j])
	_wash(LAKE, 747, Color("b5715d"), Color("112032"))
	_wash(747, 900, Color("112032"), INK)
	for i in 950:
		var p := Vector2(rng.randf_range(0, 1600), LAKE + rng.randf_range(0, 230))
		draw_line(p, p + Vector2(rng.randf_range(4, 97), 0), Color(0.22, 0.17, 0.24, 0.22), rng.randf_range(1, 2.6))
	# Houses on the shore, with light across the narrows.
	draw_colored_polygon(PackedVector2Array([Vector2(819, 550), Vector2(1060, 520), Vector2(1230, 485),
		Vector2(1600, 415), Vector2(1600, 618), Vector2(1360, 582)]), Color("172232"))
	for i in 56:
		var x := rng.randf_range(1048, 1590)
		var y := 548 - rng.randf_range(-9, 24 + (x - 1048) * 0.18)
		var s := rng.randf_range(4, 15)
		draw_colored_polygon(PackedVector2Array([Vector2(x - s, y), Vector2(x, y - 1.6 * s),
			Vector2(x + s, y)]), INK)
		draw_rect(Rect2(x - 1.5, y - 4, 3, 4), Color("ffb658"))
		draw_circle(Vector2(x, y - 2), 7, Color(1, 0.47, 0.19, 0.1))
	# Foreground headlands and a windblown line of pines.
	for j in 2:
		var slope := PackedVector2Array([Vector2(0, 900)])
		for i in 401:
			var x := i * 4.0
			var y := 708 + 103 * j + 58 * sin(x * 0.005 + j * 2.7) + 18 * sin(x * 0.02) + rng.randf_range(-4, 4)
			y -= maxf(x - 1220, 0) * 0.7
			slope.append(Vector2(x, y))
			if x > 1030 and rng.randf() < 0.26:
				_pine(Vector2(x, y + 6), rng.randf_range(30, 55 + (x - 1030) * 0.34), [Color("142031"), INK][j])
		slope.append(Vector2(1600, 900))
		draw_colored_polygon(slope, [Color("142031"), INK][j])
	draw_colored_polygon(PackedVector2Array([Vector2(0, 592), Vector2(91, 632), Vector2(297, 654), Vector2(391, 692),
		Vector2(378, 713), Vector2(406, 730), Vector2(378, 773), Vector2(684, 887), Vector2(741, 900), Vector2(0, 900)]), INK)
	for i in 41:
		var x := rng.randf_range(0, 166)
		_pine(Vector2(x, 645), (176 - x) * rng.randf_range(0.4, 1.7), INK)
	_traveller(Vector2(251, 666), 1.05)
	_traveller(Vector2(209, 655), 0.66)
	draw_line(Vector2(267, 605), Vector2(275, 668), Color("3b2931"), 3.2, true)
	# Quiet the centre behind the title and controls.
	for i in 40:
		var x := 250.0 + i * 11
		var a := 0.80 * smoothstep(0, 1, i / 40.0)
		var b := 0.80 * smoothstep(0, 1, (i + 1) / 40.0)
		for side in [1, -1]:
			var x0: float = 800 + side * (800 - x)
			var x1: float = x0 - side * 11
			draw_polygon(PackedVector2Array([Vector2(x0, 0), Vector2(x1, 0), Vector2(x1, 900), Vector2(x0, 900)]),
				PackedColorArray([Color(INK, 0.11 * a), Color(INK, 0.11 * b), Color(INK, b), Color(INK, a)]))
	draw_polygon(PackedVector2Array([Vector2(690, 0), Vector2(910, 0), Vector2(910, 900), Vector2(690, 900)]),
		PackedColorArray([Color(INK, 0.088), Color(INK, 0.088), Color(INK, 0.8), Color(INK, 0.8)]))
	_wash(750, 900, Color(INK, 0), INK)


func _pine(p: Vector2, h: float, color: Color) -> void:
	draw_line(p, p - Vector2(0, h * 0.83), color, h * 0.035)
	for j in 6:
		var w := h * (0.05 + j * 0.023)
		var v := p - Vector2(0, h * (1 - j * 0.12))
		draw_colored_polygon(PackedVector2Array([v, v + Vector2(-w, 0.31 * h),
			v + Vector2(0, 0.26 * h), v + Vector2(w, 0.32 * h)]), color)


func _traveller(p: Vector2, s: float) -> void:
	draw_circle(p - Vector2(0, 77) * s, 8.4 * s, INK)
	draw_arc(p - Vector2(0, 77) * s, 8.3 * s, -1.8, 0.4, 14, Color("ffb265"), 1.3, true)
	var cloak := PackedVector2Array()
	for v in [Vector2(-8,-71), Vector2(5,-71), Vector2(14,-60), Vector2(20,-42), Vector2(14,-44),
			Vector2(18,-13), Vector2(11,-14), Vector2(12,4), Vector2(3,3), Vector2(0,-16),
			Vector2(-6,3), Vector2(-14,3), Vector2(-12,-16), Vector2(-29,-21), Vector2(-18,-39)]:
		cloak.append(p + s * v)
	draw_colored_polygon(cloak, INK)
	draw_polyline(cloak.slice(1,4), Color("e57a44"), 1.5, true)


func _glimmers() -> void:
	_lights.draw_set_transform(Vector2.ZERO, 0, size / Vector2(1600, 900))
	for i in 154:
		var t := i / 154.0
		var x := SUN.x + (24 + 72 * t) * sin(i * 13.3) + 6 * cos(i * 2.1 + _time)
		var w := (42 - t * 31) * (0.7 + 0.3 * sin(i + 1.8 * _time))
		var p := Vector2(x, LAKE + t * 167)
		_lights.draw_line(p - Vector2(w, 0), p + Vector2(w, 0), Color(1, 0.78, 0.48, (1 - t) * 0.59), 1.7)
	Flame.paint_flame(_lights, Vector2(267, 605), 0.7, _time)
	for i in 42:
		var k := fmod(0.13 * _time + 0.713 * i, 1)
		var p := Vector2(267 - 46 * k + 17 * sin(i * 2 + k * 3), 594 - k * 113)
		_lights.draw_circle(p, 1.45 - k, Color(1, 0.7, 0.32, 1 - k))
