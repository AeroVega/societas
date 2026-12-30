# Compact causal steps use ordinary labels so the same words can be read
# without colour, icons, pointing at the world, or animation.
extends RefCounted


static func chain(steps: Array, linked := true) -> PanelContainer:
	var plate := PanelContainer.new()
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 10, Color(ShellTheme.ACCENT, 0.22)))
	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 7)
	plate.add_child(row)
	for i in steps.size():
		if i > 0:
			if linked:
				var arrow := ShellTheme.label("→", ShellTheme.BODY, ShellTheme.ACCENT, null, false)
				arrow.size_flags_vertical = Control.SIZE_SHRINK_CENTER
				row.add_child(arrow)
			else:
				var rule := ColorRect.new()
				rule.color = Color(ShellTheme.ACCENT, 0.22)
				rule.custom_minimum_size.x = 1
				rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
				row.add_child(rule)
		var step: Array = steps[i]
		var col := VBoxContainer.new()
		col.mouse_filter = Control.MOUSE_FILTER_IGNORE
		col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		col.add_theme_constant_override("separation", 3)
		col.add_child(ShellTheme.label(step[0], ShellTheme.SMALL, ShellTheme.MUTED))
		col.add_child(ShellTheme.label(step[1], ShellTheme.SMALL, step[2], ShellTheme.bold()))
		row.add_child(col)
	return plate


static func salt_units(amount: float) -> String:
	if amount == 0.0:
		return "0"
	return "<0.1" if amount < 0.1 else "%.1f" % amount


# An outlook compares the coming year with and without the proposed cast.
# The receipt separately counts production attributed to the cast over time.
static func weather_estimate(effects: Array) -> Vector2:
	var food := Vector2.ZERO
	for fx in effects:
		var months := (float(fx.food_after) - float(fx.food_before)) * 12.0 * float(fx.people)
		food.x += maxf(months, 0.0)
		food.y += maxf(-months, 0.0)
	return food
