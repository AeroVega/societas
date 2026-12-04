# A dark backdrop with faint stars for the menu screens, drawn in code (no
# image asset).
class_name Starfield
extends Control

var _stars := PackedVector3Array()  # x, y in 0..1, brightness


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	var rng := RandomNumberGenerator.new()
	rng.seed = 20261203
	for i in 900:
		_stars.append(Vector3(rng.randf(), rng.randf(), pow(rng.randf(), 3.0) * 0.7 + 0.1))
	resized.connect(queue_redraw)


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), UiTheme.BG)
	for s in _stars:
		draw_rect(Rect2(Vector2(s.x * size.x, s.y * size.y), Vector2(1.6, 1.6)), Color(s.z, s.z, s.z * 1.08))
