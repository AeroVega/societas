# A column is the same season in both futures. Selecting one only moves
# the camera. Each column comes from the two isolated simulations.
extends VBoxContainer

signal visit(mark: Dictionary)

const FED := Color("92e3cb")
const HUNGRY := Color("ff997e")
const HOME := Color("ffd680")
const HINT := "Pick a season to visit.   + Fed    − Hungry"
var _buttons: Array[Button] = []
var _caption := UiTheme.note("")


func _init() -> void:
	add_theme_constant_override("separation", 3)
	_caption.add_theme_color_override("font_color", UiTheme.TEXT)
	_caption.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_caption.autowrap_mode = TextServer.AUTOWRAP_OFF
	_caption.clip_text = true
	_caption.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	add_child(_caption)


func show_paths(paths: Array) -> void:
	_buttons.clear()
	for row in get_children():
		if row != _caption:
			remove_child(row)
			row.queue_free()
	_caption.text = HINT
	_caption.tooltip_text = "Each column is one season. The gold border marks a new camp."
	var group := ButtonGroup.new()
	for i in 2:
		for start in range(0, paths[i].timeline.size(), 8):
			var row := HBoxContainer.new()
			row.add_theme_constant_override("separation", 3)
			add_child(row)
			var choice := "Stay" if i == 0 else "Pass"
			var label := UiTheme.heading(choice if start == 0 else "", 14)
			label.custom_minimum_size.x = 42
			label.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			row.add_child(label)
			for j in range(start, mini(start + 8, paths[i].timeline.size())):
				var mark: Dictionary = paths[i].timeline[j]
				var tint := FED if mark.fed else HUNGRY
				var short_name := String(mark.get("name", ""))
				if short_name == "":
					short_name = String(mark.get("place", "")).rsplit(" of ", true, 1)[-1].capitalize()
				var meal := "%d%% at %s" % [roundi(mark.ration * 100), short_name] if mark.has("site") else "No surviving site"
				var detail := "%s  ·  Season %d  ·  %s" % [choice, j + 1, meal]
				if mark.camp:
					detail += "  ·  New camp"
				var b := UiTheme.button("+" if mark.fed else "−", _choose.bind(mark, detail), true)
				b.button_group = group
				b.custom_minimum_size = Vector2(24, 30)
				b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
				b.add_theme_font_size_override("font_size", 17)
				b.add_theme_color_override("font_color", tint)
				b.add_theme_color_override("font_pressed_color", Color.WHITE)
				for state in ["normal", "hover", "pressed"]:
					var alpha := 0.15 if state == "normal" else 0.38
					var rim := HOME if mark.camp else Color(tint, 0.26 if state == "normal" else 0.95)
					var box := UiTheme._box(Color(tint, alpha), rim, 3, 1)
					if mark.camp:
						box.border_width_top = 3
					b.add_theme_stylebox_override(state, box)
				b.tooltip_text = detail + ("\nEveryone ate enough." if mark.fed else "\nAt least one home fell short.")
				b.accessibility_name = b.tooltip_text
				b.mouse_entered.connect(_describe.bind(detail))
				b.focus_entered.connect(_describe.bind(detail))
				b.mouse_exited.connect(_restore.bind(group))
				row.add_child(b)
				b.set_meta("detail", detail)
				_buttons.append(b)
	show()


func _describe(detail: String) -> void:
	_caption.text = detail


func _restore(group: ButtonGroup) -> void:
	var chosen := group.get_pressed_button()
	_caption.text = chosen.get_meta("detail") if chosen else HINT


func _choose(mark: Dictionary, detail: String) -> void:
	_describe(detail)
	if mark.has("site"):
		visit.emit(mark)
