# These are ordinary paused worlds. The player can follow each beyond its opening.
extends PanelContainer

signal closed
signal resume

const FIRE := preload("res://scripts/ui/flame_art.gd")
const BOOK := [
	["First-rains.soc", "First Rains", "Three hundred people look to the sky. What can you promise them?", "promise"],
	["Fire.soc", "Carry the Flame", "Two homes need the same fire. Look two years ahead before you choose.", "flame"],
	["Bowl.soc", "The Spare Bowl", "Grain has come back over the hills. Follow it home and choose an heir.", "bowl"],
	["Lilada.soc", "The Price of Rain", "Lilada needs rain. Who can afford to give it up?", "aim-rain"],
]
const SKY := [
	["263855", "f2af68", "9de1d0"], ["13132e", "c76149", "ffbe66"],
	["293453", "f9bc84", "f6cc73"], ["14283f", "82a7ac", "91ddf2"],
]
var _land := Control.new()
var _status := UiTheme.note("")
var _page := -1
var _choices: Array[Button] = []


static func folder() -> String:
	var root := OS.get_executable_path().get_base_dir()
	if OS.has_feature("editor") and FileAccess.file_exists("res://project.godot"):
		return ProjectSettings.globalize_path("res://").path_join("../build/playtest").simplify_path()
	return root


static func available() -> bool:
	for entry in BOOK:
		if FileAccess.file_exists(folder().path_join(entry[0])):
			return true
	return false


func _ready() -> void:
	add_theme_stylebox_override("panel", UiTheme._elevated_box(Color("15100cfb"), Color("ffd38658"), 6, 14, 12))
	GildedOrnament.decorate(self, "dialog")
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 7)
	add_child(col)
	col.custom_minimum_size.x = 660
	_land.custom_minimum_size.y = 116
	_land.clip_contents = true
	_land.draw.connect(_draw_land)
	col.add_child(_land)
	var intro := UiTheme.note("Four possible histories of one people. Start anywhere. Each world waits for you to act.")
	intro.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	col.add_child(intro)
	for i in BOOK.size():
		var entry: Array = BOOK[i]
		var button := UiTheme.button("", _start.bind(i))
		button.custom_minimum_size.y = 54
		button.disabled = not FileAccess.file_exists(folder().path_join(entry[0]))
		button.accessibility_name = entry[1] + ". " + entry[2]
		button.mouse_entered.connect(_preview.bind(i))
		button.focus_entered.connect(_preview.bind(i))
		_choices.append(button)
		col.add_child(button)
		var number := UiTheme.heading("0%d" % (i + 1), 16)
		number.position = Vector2(15, 16)
		number.mouse_filter = Control.MOUSE_FILTER_IGNORE
		button.add_child(number)
		var name_label := UiTheme.heading(entry[1], 16)
		name_label.position = Vector2(58, 5)
		name_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
		button.add_child(name_label)
		var desc := UiTheme.note(entry[2] if not button.disabled else "This opening is missing from the playtest folder.")
		desc.autowrap_mode = TextServer.AUTOWRAP_OFF
		desc.position = Vector2(58, 29)
		desc.mouse_filter = Control.MOUSE_FILTER_IGNORE
		desc.add_theme_color_override("font_color", UiTheme.TEXT)
		button.add_child(desc)
	col.add_child(_status)
	_status.text = "Story saves stay separate from your sandbox worlds."
	var row := HBoxContainer.new()
	col.add_child(row)
	row.add_child(UiTheme.button("Back", closed.emit))
	var space := Control.new()
	space.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(space)
	row.add_child(UiTheme.button("Load a story save", resume.emit))
	_preview(0)
	for b in _choices:
		if not b.disabled:
			b.grab_focus()
			break


func _preview(i: int) -> void:
	if _page == i:
		return
	_page = i
	_land.queue_redraw()
	for j in _choices.size():
		var box := UiTheme._box(Color(Color(SKY[j][2]), 0.11 if j == i else 0.021),
			Color(Color(SKY[j][2]), 0.6 if j == i else 0.1), 4)
		_choices[j].add_theme_stylebox_override("normal", box)


func _start(i: int) -> void:
	var f := FileAccess.open(folder().path_join(BOOK[i][0]), FileAccess.READ)
	if f and f.get_length() > 0 and f.get_length() <= 16 * 1024 * 1024:
		var bytes := f.get_buffer(f.get_length())
		if SimCore.read_save_info(bytes.slice(0, 8192)).get("ok", false):
			Game.start_story(BOOK[i][3], bytes)
			return
	_status.text = "This story could not be read. Try another opening."


# The same river in different light. The foreground hills frame the water.
func _draw_land() -> void:
	var w := _land.size.x
	var sky: Array = SKY[_page]
	for i in 58:
		_land.draw_rect(Rect2(0, 2 * i, w, 2), Color(sky[0]).lerp(Color(sky[1]), minf(1, pow(i / 40.0, 1.5))))
	for i in 70:
		_land.draw_circle(Vector2(fmod(i * 71.4, w), fmod(i * 17.23, 58)), 0.75, Color(1, 0.95, 0.85, 0.54))
	var sun := Vector2(w * 0.75, [55, 28, 42, 55][_page])
	for i in 6:
		_land.draw_circle(sun, 56 - i * 6, Color(1, 0.85, 0.57, 0.055))
	_land.draw_circle(sun, 17, Color("ffe4af"))
	if _page == 1:
		_land.draw_circle(sun + Vector2(6, -4), 16, Color("422538"))
	for j in 3:
		var points := PackedVector2Array([Vector2(0, 82)])
		for i in 121:
			var y := 54 + 10 * j + sin(i * 0.16 + j * 5) * 9 + cos(i * 0.5 + j) * 3 + sin(i * 1.9) * 1.4
			points.append(Vector2(w * i / 120, minf(81, y)))
		points.append(Vector2(w, 82))
		_land.draw_colored_polygon(points, Color(sky[0]).lerp(Color("101820"), 0.3 * j).lerp(Color(sky[1]), 0.27 - j * 0.12))
	for i in 35:
		_land.draw_rect(Rect2(0, 82 + i, w, 1), Color(sky[0]).lerp(Color(sky[2]), 0.41 - i * 0.01))
		_land.draw_rect(Rect2(sun.x + sin(i * 4.7) * 12 - i * 0.8, 82 + i, 3 + i * 1.2, 1), Color("ffe6aa90"))
	for j in [0, 1]:
		var bank := PackedVector2Array([Vector2(0, 82), Vector2(w * 0.61, 84), Vector2(w * 0.47, 89),
			Vector2(w * 0.53, 94), Vector2(w * 0.36, 105), Vector2(w * 0.66, 116), Vector2(0, 116)])
		if j:
			for i in bank.size():
				bank[i].x = w - bank[i].x * 0.34
				bank[i].y += 6
		_land.draw_colored_polygon(bank, Color("0e1822"))
	for i in 9:
		var x := 32 + i * 21.0
		_land.draw_colored_polygon(PackedVector2Array([Vector2(x - 13, 86), Vector2(x, 68 + i % 3 * 3), Vector2(x + 13, 86)]), Color("101923"))
		_land.draw_circle(Vector2(x, 81), 1.7, Color(sky[2]))
	if _page == 1:
		FIRE.paint_flame(_land, Vector2(233, 101), 0.95, 0.2)
	if _page == 2:
		for i in 24:
			_land.draw_circle(Vector2(210 + i * 16, 88 + sin(i * 0.32) * 7), 1.6, Color(sky[2]))
	if _page == 3 or _page == 0:
		for i in 70:
			var v := Vector2(w - fmod(i * 11.71, 210), fmod(i * 7.93, 85))
			_land.draw_line(v, v + Vector2(-3, 8), Color(0.82, 0.94, 1, 0.32), 1, true)
	_land.draw_string(ShellTheme.display(), Vector2(21, 42), "Stories of the Aru", HORIZONTAL_ALIGNMENT_LEFT, -1, 29, ShellTheme.GOLD_TITLE)
