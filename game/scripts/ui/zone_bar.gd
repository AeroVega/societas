# Habitable-zone strip: the zone as a band, the orbit's average distance as a
# tick, and its nearest and farthest points as markers that turn red when
# they leave the zone (technical design 3.8).
extends Control

var zone_inner := 0.95
var zone_outer := 1.68
var semi_major := 1.0
var perihelion := 1.0
var aphelion := 1.0
var scale_ref := 1.0  # zone distance D; the strip spans 0.55 D to 2.4 D


func _ready() -> void:
	custom_minimum_size = Vector2(0, 34)
	tooltip_text = "Green band: habitable zone. White tick: average orbit.\nMarkers: nearest and farthest points (red when outside the zone)."


func show_orbit(d: float, inner: float, outer: float, a: float, peri: float, aph: float) -> void:
	scale_ref = d
	zone_inner = inner
	zone_outer = outer
	semi_major = a
	perihelion = peri
	aphelion = aph
	queue_redraw()


func _x(au: float) -> float:
	var lo := 0.55 * scale_ref
	var hi := 2.4 * scale_ref
	return clampf((au - lo) / (hi - lo), 0.0, 1.0) * size.x


func _draw() -> void:
	var h := size.y
	var mid := h * 0.45
	draw_rect(Rect2(0, mid - 3, size.x, 6), Color(0.25, 0.27, 0.32))
	draw_rect(Rect2(_x(zone_inner), mid - 6, _x(zone_outer) - _x(zone_inner), 12), Color(0.30, 0.62, 0.38, 0.9))
	if aphelion > perihelion + 1e-6:
		draw_line(Vector2(_x(perihelion), mid), Vector2(_x(aphelion), mid), Color(1, 1, 1, 0.5), 2.0)
	for p in [perihelion, aphelion]:
		var outside: bool = p < zone_inner - 1e-6 or p > zone_outer + 1e-6
		var c := Color(0.95, 0.30, 0.25) if outside else Color(0.95, 0.95, 0.85)
		draw_circle(Vector2(_x(p), mid), 4.5, c)
	draw_line(Vector2(_x(semi_major), mid - 9), Vector2(_x(semi_major), mid + 9), Color.WHITE, 2.0)
	var font := get_theme_default_font()
	var fs := 11
	draw_string(font, Vector2(_x(zone_inner) - 2, h), "%.2f" % zone_inner, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(0.7, 0.8, 0.7))
	draw_string(font, Vector2(_x(zone_outer) - 22, h), "%.2f AU" % zone_outer, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(0.7, 0.8, 0.7))
