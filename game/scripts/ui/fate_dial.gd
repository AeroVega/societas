# One danger dial of the planet's fate: a track with a red zone at its end
# (past the point of no return), filled to the core's danger reading. The
# fill eases toward each new reading, warms in colour as it climbs, and the
# red zone glows once the needle is in it.
extends Control

const RED := Color(0.93, 0.33, 0.27)

var label := ""
var value := 0.0        # the core's reading, 0 to 1
var _shown := 0.0
var _hot := true        # warm (greenhouse) or cold (freeze) colours


func setup(title: String, hot: bool) -> void:
	label = title
	_hot = hot
	custom_minimum_size = Vector2(0, 30)
	tooltip_text = ("Runaway greenhouse: past the red line the oceans boil away and nothing brings them back."
		if hot else "Runaway freeze: past the red line the planet locks in ice and its air thins for good.")
	mouse_filter = Control.MOUSE_FILTER_PASS


func set_value(v: float) -> void:
	value = clampf(v, 0.0, 1.0)


func _process(delta: float) -> void:
	var k := 1.0 if UiMotion.reduced() else 1.0 - exp(-delta / 0.18)
	var next := lerpf(_shown, value, k)
	if absf(next - _shown) > 0.0005 or (_shown >= 0.8 and value >= 0.8):
		_shown = next
		queue_redraw()


func _draw() -> void:
	var font := get_theme_default_font()
	var fs := UiTheme.FONT_SIZE - 3
	draw_string(font, Vector2(0, 11), label, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, UiTheme.MUTED)
	var track := Rect2(0, 17, size.x, 8)
	draw_rect(track, Color(1, 1, 1, 0.07))
	# The red zone: the last fifth of the track.
	var zone := Rect2(track.position.x + track.size.x * 0.8, track.position.y, track.size.x * 0.2, track.size.y)
	var inside := _shown >= 0.8
	var glow := 0.35 + (0.25 * (0.5 + 0.5 * sin(Time.get_ticks_msec() / 260.0)) if inside and not UiMotion.reduced() else 0.0)
	draw_rect(zone, Color(RED, glow if inside else 0.28))
	var cool := Color(0.55, 0.78, 0.95) if not _hot else Color(0.95, 0.80, 0.45)
	var fill_col := cool.lerp(RED, smoothstep(0.45, 0.85, _shown))
	draw_rect(Rect2(track.position, Vector2(track.size.x * _shown, track.size.y)), fill_col)
	# A tick at the point of no return.
	var x := zone.position.x
	draw_line(Vector2(x, track.position.y - 3), Vector2(x, track.end.y + 3), Color(RED, 0.9), 1.0)
