# A first-person memory of the first delivery and the living homes that
# shared the fire. A vanished route keeps its original path on this map.
extends VBoxContainer

const GOLD := Color("f4c372")
const TEAL := Color("94dbcd")
var main: Node
var _picture := Control.new()
var _voice := UiTheme.note("")
var _caption := UiTheme.note("")
var _food := UiTheme.note("")
var _homes := OptionButton.new()
var _details := UiTheme.note("")
var _road: Button
var _record: Button
var _follow: Button
var _visit: Button
var _rain: Button
var _key := []
var _legacy := {}
var _gift := {}
var _groups := {}
var _id := -1


func setup(game: Node) -> void:
	main = game
	add_theme_constant_override("separation", 6)
	_picture.custom_minimum_size = Vector2(304, 87)
	_picture.draw.connect(_draw_bowl)
	add_child(_picture)
	add_child(_voice)
	_voice.add_theme_color_override("font_color", Color("ffe8bc"))
	_voice.add_theme_font_size_override("font_size", 15)
	add_child(_caption)
	_food.add_theme_color_override("font_color", TEAL)
	add_child(_food)
	var journey := HBoxContainer.new()
	add_child(journey)
	_road = UiTheme.button("First journey", frame)
	journey.add_child(_road)
	journey.add_child(UiTheme.button("Origins", func(): main.show_record_chain(_legacy.source)))
	_record = UiTheme.button("Delivery", func(): main.show_record_chain(_legacy.record))
	journey.add_child(_record)
	add_child(HSeparator.new())
	_homes.fit_to_longest_item = false
	_homes.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_homes.item_selected.connect(func(i): select_home(_homes.get_item_id(i)))
	add_child(_homes)
	add_child(_details)
	var actions := HBoxContainer.new()
	add_child(actions)
	_visit = UiTheme.button("Visit", func(): main.show_problem(_groups[_id].direction))
	actions.add_child(_visit)
	_rain = UiTheme.button("Aim rain", func(): main.aim_weather(0, _groups[_id].direction, _id))
	actions.add_child(_rain)
	actions.add_child(UiTheme.button("Next season   ›", func(): main.sim.run_until(TimeNote.SEASON)))
	_follow = UiTheme.button("Start the next watch here", func(): main.ui.part2.toggle_flame(_id))
	_follow.add_theme_color_override("font_color", GOLD)
	add_child(_follow)


func refresh(so: Dictionary, force := false) -> void:
	var m: Dictionary = so.bowl
	if m.is_empty():
		return
	var key := [so.season, m.source, m.gifts, so.flame.origin, so.mana]
	if not force and key == _key:
		return
	_key = key
	if force or m.record != _legacy.get("record", -2):
		_gift = main.sim.first_gift()
		_id = m.to
	_legacy = m
	_groups = {}
	_homes.clear()
	for g in main.groups():
		if not m.homes.has(g.id):
			continue
		_groups[g.id] = g
		var role := ""
		if g.id == m.from:
			role = "Gave   ·   "
		elif g.id == m.to:
			role = "Received   ·   "
		_homes.add_item(role + Game.sentence(g.place), g.id)
	if not _groups.has(_id):
		_id = -1 if _groups.is_empty() else _groups.keys()[0]
	_record.visible = not _gift.is_empty()
	_road.visible = _record.visible
	var left := "%s left" % ShellPage.seasons(m.left) if m.left > 0 else "Their custom has ended"
	if _gift.is_empty():
		_voice.text = "They keep an empty bowl for the people who once shared their fire."
		_caption.text = "For a generation, these homes can send food without asking for anything in return. They need a settled home, a surplus, a willing neighbour in need and an open route."
		_food.text = "%s   ·   %s" % [Part2Hud.count(_groups.size(), "home"), left]
	else:
		var parts := String(_gift.account).rsplit("   /   ", true, 1)
		_voice.text = "“%s”" % parts[0]
		_caption.text = "%s   ·   Year %d" % [parts[-1], Game.part2_year(_gift.years)]
		_food.text = "First gift   ·   %.1f sent   /   %.1f arrived\n%.1f person-months received in all   ·   %s" % [
			_gift.sent, _gift.arrived, m.arrived, left]
		_food.tooltip_text = "Food measured in person-months. Travellers eat and cargo can spoil on the way. The line remembers the first journey."
	_follow.visible = not so.flame.active
	select_home(_id)
	if force:
		frame()


func select_home(id: int) -> void:
	if not _groups.has(id):
		_id = -1
		_details.text = "These homes are gone. Their story remains."
		_homes.disabled = true
		_visit.disabled = true
		_rain.disabled = true
		_follow.disabled = true
		return
	_id = id
	_homes.disabled = false
	_homes.select(_homes.get_item_index(id))
	_visit.disabled = false
	_rain.disabled = main.state.society.mana < main.tool_cost(0)
	_follow.disabled = false
	var g: Dictionary = _groups[id]
	_details.text = "Today   ·   %s people   ·   %s in store" % [Part2Hud.num(g.population), Part2Hud.months(g.stores_years)]


func frame() -> void:
	if _gift.is_empty():
		if _groups.has(_id):
			main.show_problem(_groups[_id].direction)
		return
	var path: PackedVector3Array = _gift.path
	var mid := path[0].slerp(path[-1], 0.5)
	main.show_problem(mid)
	if main.region_view.close or (main.locked() and main.sim.knows_place(mid)):
		var reach := 0.0
		for p in path:
			reach = maxf(reach, mid.angle_to(p))
		main.frame_family(mid, reach)


func journey() -> Dictionary:
	return _gift if is_visible_in_tree() else {}


func _draw_bowl() -> void:
	var w := _picture.size.x
	var mid := w * 0.5
	for i in 12:
		_picture.draw_rect(Rect2(0, 7.3 * i, w, 7.4), Color("1c3543").lerp(Color("ed9755"), pow(i / 11.0, 2)))
	_picture.draw_circle(Vector2(mid, 45), 37, Color("ffd28a"))
	for i in 2:
		var ridge := PackedVector2Array([Vector2(0, 87)])
		for j in 51:
			ridge.append(Vector2(j / 50.0 * w, 50 + i * 15 + sin(j * 0.27 + i) * 9 + cos(j * 0.4) * 3))
		ridge.append(Vector2(w, 87))
		_picture.draw_colored_polygon(ridge, [Color("674951"), Color("212837")][i])
	for side in [-1, 1]:
		for i in 3:
			var x: float = mid + side * (88 + i * 21)
			var y := 62 - i * 4
			_picture.draw_rect(Rect2(x - 8, y, 16, 12), Color("141d27"))
			_picture.draw_colored_polygon(PackedVector2Array([Vector2(x - 12, y), Vector2(x, y - 13), Vector2(x + 12, y)]), Color("141d27"))
			_picture.draw_rect(Rect2(x - 2, y + 3, 3, 5), GOLD)
	# A red clay bowl with an incised herringbone band and individual grains.
	var c := Vector2(mid, 43)
	_picture.draw_colored_polygon(PackedVector2Array([c + Vector2(-45, 0), c + Vector2(45, 0),
		c + Vector2(34, 19), c + Vector2(20, 29), c + Vector2(-20, 29), c + Vector2(-34, 19)]), Color("943e2d"))
	_picture.draw_rect(Rect2(mid - 22, 71, 44, 5), Color("c3643f"))
	for i in 8:
		var x := mid - 36 + i * 9
		_picture.draw_polyline(PackedVector2Array([Vector2(x, 54), Vector2(x + 4.5, 60), Vector2(x + 9, 54)]), GOLD, 1.5, true)
	for i in 45:
		var x := fmod(i * 17.71, 73.0) - 36.5
		var y := fmod(i * 11.31, 18.0) * (1.0 - absf(x) / 39)
		var pos := c + Vector2(x, -y)
		_picture.draw_line(pos, pos + Vector2(4, -3), Color("ffe6a5") if i % 2 else Color("cc833e"), 3, true)
	_picture.draw_line(c - Vector2(45, 0), c + Vector2(45, 0), Color("ed9a63"), 6)
