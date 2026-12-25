# A scale with preset ticks and the previous edit's open marker.
extends Control

const GOOD := Color(0.44, 0.79, 0.81)
const HARD := Color(1.0, 0.60, 0.32)

var title := ""
var display := ""
var value := -1.0
var previous := -1.0
var ticks := PackedFloat32Array()
var higher_is_harder := false
var compact := false


func setup(label_text: String, is_compact := false, harder := false) -> void:
	title = label_text
	compact = is_compact
	higher_is_harder = harder
	custom_minimum_size = Vector2(0, 8 if compact else 29)
	mouse_filter = Control.MOUSE_FILTER_IGNORE if compact else Control.MOUSE_FILTER_PASS


func update_value(now: float, text: String, before := -1.0) -> void:
	if value == now and display == text and previous == before:
		return
	value = now
	display = text
	previous = before
	queue_redraw()


func _draw() -> void:
	var color := UiTheme.MUTED if value < 0.0 else GOOD.lerp(HARD, value if higher_is_harder else 1.0 - value)
	if not compact:
		var font := get_theme_default_font()
		var fs := ShellTheme.px(ShellTheme.MIN_FONT)
		draw_string(font, Vector2(0, fs), title, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, UiTheme.MUTED)
		var width := font.get_string_size(display, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		draw_string(font, Vector2(size.x - width, fs), display, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, color)
	var track := Rect2(1, 1 if compact else 21, size.x - 2, 5)
	draw_rect(track, Color(UiTheme.ACCENT, 0.15))
	if value >= 0.0:
		draw_rect(Rect2(track.position, Vector2(track.size.x * value, track.size.y)), color)
	for tick in ticks:
		var x := track.position.x + track.size.x * tick
		draw_line(Vector2(x, track.end.y + 1), Vector2(x, track.end.y + 4), Color(UiTheme.GOLD_BRIGHT, 0.55))
	if previous >= 0.0 and absf(previous - value) >= 0.0005:
		var x := track.position.x + track.size.x * previous
		draw_rect(Rect2(x - 2, track.position.y - 2, 4, track.size.y + 4), Color(UiTheme.GOLD_BRIGHT, 0.92), false)
