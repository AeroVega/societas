# The held brush's clock (scripts/brush_engine.gd), without a world:
# the same hold lays down the same at any frame rate, moving or resting, and
# letting go stops it. Exits 0 on pass.
#   godot --headless --path game --script res://tests/brush_test.gd
extends SceneTree

const PLANET_KM := 6371.0
const FRAME_RATES := [12.0, 30.0, 60.0, 144.0, 240.0]

var _failures := 0


func _check(condition: bool, what: String) -> void:
	print(("  ok    " if condition else "  FAIL  ") + what)
	if not condition:
		_failures += 1


func _place(angle: float) -> Vector3:
	return Vector3(sin(angle), 0.0, cos(angle))


# Holds for `seconds` at `fps` while the pointer goes `sweep` radians at an even pace.
func _hold(fps: float, seconds: float, sweep: float, radius_km := 40.0) -> Array:
	var brush := BrushEngine.new()
	var dabs: Array = brush.press(_place(0.0))
	var frames := int(round(seconds * fps))
	for i in frames:
		dabs.append_array(brush.tick(1.0 / fps, _place(sweep * (i + 1) / frames), radius_km, PLANET_KM))
	brush.release()
	_check(brush.tick(1.0, _place(sweep), radius_km, PLANET_KM).is_empty(), "nothing more after letting go (%d fps)" % int(fps))
	return dabs


static func _total(dabs: Array) -> float:
	return dabs.reduce(func(sum, d): return sum + d[1], 0.0)


func _initialize() -> void:
	print("Brush test")
	var click := BrushEngine.new()
	var dabs := click.press(_place(0.0))
	for i in 11:
		dabs.append_array(click.tick(1.0 / 60.0, _place(0.0), 40.0, PLANET_KM))
	click.release()
	_check(dabs.size() == 1 and is_equal_approx(dabs[0][1], 1.0), "a click is one full dab")

	# 2 s: the click's dab, then 18 steps after the first 0.2 s.
	var want := 1.0 + BrushEngine.RATE * BrushEngine.STEP_S * 18.0
	for sweep in [0.0, 0.05]:
		var how := "resting" if sweep == 0.0 else "moving"
		for fps in FRAME_RATES:
			var got := _total(_hold(fps, 2.0, sweep))
			_check(absf(got - want) < BrushEngine.RATE * BrushEngine.STEP_S * 1.01,
				"%s, %d fps: %.3f strengths in 2 s (%.3f)" % [how, int(fps), got, want])

	var moved := _hold(60.0, 2.0, 0.05)
	var far := 0.0
	for i in range(1, moved.size()):
		far = maxf(far, (moved[i][0] as Vector3).angle_to(moved[i - 1][0]) * PLANET_KM)
	_check(far <= 40.0 * BrushEngine.SPACING * 2.0, "a moving brush leaves no gaps (%.1f km apart at most)" % far)
	_check((moved[-1][0] as Vector3).angle_to(_place(0.05)) < 0.004, "and reaches the pointer")

	var flick := BrushEngine.new()
	flick.press(_place(0.0))
	var burst := flick.tick(0.35, _place(1.0), 12.0, PLANET_KM)
	_check(burst.size() <= BrushEngine.MAX_SPLIT * BrushEngine.MAX_BEHIND, "a flick across the world is bounded (%d dabs)" % burst.size())
	_check(flick.tick(30.0, _place(1.0), 12.0, PLANET_KM).size() <= BrushEngine.MAX_BEHIND, "a stalled frame is not made up without end")

	var gap := BrushEngine.new()
	gap.press(_place(0.0))
	_check(gap.tick(5.0, Vector3.ZERO, 40.0, PLANET_KM).is_empty(), "off the globe, nothing is laid")
	var back := gap.tick(0.11, _place(0.4), 40.0, PLANET_KM)
	_check(not back.is_empty() and back.all(func(d): return (d[0] as Vector3).angle_to(_place(0.4)) < 1e-3),
		"and coming back paints only where the pointer is")

	print("PASS" if _failures == 0 else "FAIL: %d" % _failures)
	quit(0 if _failures == 0 else 1)
