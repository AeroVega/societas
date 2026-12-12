# Spend at a living community. The simulation checks its identity again on receipt.
extends VBoxContainer

const NAMES := ["Keeper of grain", "River engineer", "Maker of ploughs", "Rite of lean years", "Guest right"]
const EFFECTS := [
	"Raise granaries. Settled farmers can store 30% more grain and lose less to spoilage.",
	"Build canals and banks. River farms gain land and can avert up to 55% of losses from floods and low water.",
	"Teach the plough. Farmers can work 25% more land per hand and open heavy soils.",
	"The whole people begin keeping more in reserve. Hunger teaches them to build granaries faster.",
	"The whole people honour peaceful guests. They become slower to raid or fight trading partners.",
]
const MODELS := [preload("res://assets/art/acumen/harvest.glb"),
	preload("res://assets/art/acumen/water.glb"), preload("res://assets/art/acumen/council.glb")]
var main: Node
var _group := -1
var _choice := OptionButton.new()
var _target := UiTheme.note("")
var _effects := UiTheme.note("")
var _terms := UiTheme.note("")
var _spend: Button
var _archive := VBoxContainer.new()
var _key := []
var map_points := []
var _view := SubViewport.new()
var _models: Array[Node3D] = []


func setup(game: Node) -> void:
	main = game
	add_theme_constant_override("separation", 7)
	var frame := SubViewportContainer.new()
	frame.custom_minimum_size = Vector2(304, 132)
	frame.stretch = true
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(frame)
	_view.own_world_3d = true
	_view.transparent_bg = true
	_view.msaa_3d = Viewport.MSAA_4X
	frame.add_child(_view)
	var camera := Camera3D.new()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 4.0
	_view.add_child(camera)
	camera.position = Vector3(3, 5, 9)
	camera.look_at_from_position(camera.position, Vector3(0, 0.55, 0))
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-52, -36, 0)
	sun.light_energy = 1.6
	_view.add_child(sun)
	var sky := Environment.new()
	sky.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	sky.ambient_light_color = Color("ffe9cc")
	sky.ambient_light_energy = 0.65
	camera.environment = sky
	for scene in MODELS:
		var model: Node3D = scene.instantiate()
		_view.add_child(model)
		_models.append(model)
	add_child(UiTheme.note("Click a community on the map or browse below."))
	var row := HBoxContainer.new()
	add_child(row)
	row.add_child(UiTheme.button("‹", _cycle.bind(-1)))
	var find := UiTheme.button("Visit community", _visit)
	find.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(find)
	row.add_child(UiTheme.button("›", _cycle.bind(1)))
	_target.add_theme_color_override("font_color", UiTheme.TEXT)
	add_child(_target)
	for i in NAMES.size():
		_choice.add_item(("Birth  ·  " if i < 3 else "Rite  ·  ") + NAMES[i])
	_choice.item_selected.connect(func(_i): refresh(main.state.society))
	add_child(_choice)
	add_child(_effects)
	_spend = UiTheme.button("", _apply)
	_spend.add_theme_color_override("font_color", Color("ffce83"))
	add_child(_spend)
	add_child(_terms)
	add_child(_archive)


func begin(cell: int) -> void:
	_key.clear()
	var so: Dictionary = main.state.society
	for g in so.groups:
		if g.cell == cell:
			_group = g.id
			break
	if _current(so).is_empty() and not so.groups.is_empty():
		_group = so.groups.front().id
	refresh(so)
	_visit()


func _current(so: Dictionary) -> Dictionary:
	for g in so.groups:
		if g.id == _group:
			return g
	return {}


func pick(direction: Vector3) -> bool:
	if not is_visible_in_tree() or main.weather_tool >= 0:
		return false
	var so: Dictionary = main.state.society
	var cell: int = main.sim.cell_at(direction)
	for g in so.groups:
		if g.cell == cell:
			select_home(g.id)
			return true
	main.ui.flash("Choose an inhabited district or use the arrows")
	return true


func select_home(id: int) -> void:
	_group = id
	refresh(main.state.society)
	_visit()


func _cycle(step: int) -> void:
	var so: Dictionary = main.state.society
	if so.groups.is_empty():
		return
	var index := 0
	for i in so.groups.size():
		if so.groups[i].id == _group:
			index = i
			break
	select_home(so.groups[posmod(index + step, so.groups.size())].id)


func _visit() -> void:
	var g := _current(main.state.society)
	if not g.is_empty():
		main.show_problem(g.direction)
		main.globe.set_selected(g.cell)
		if main.region_view.active and map_points.size() > 1:
			var radius: float = map_points.back().angle
			main.region_view.frame_family(g.direction, minf(radius, 0.06))


func _apply() -> void:
	main.sim.inspire(_group, _choice.selected)
	_spend.disabled = true
	_key.clear()


# Show the reach under current conditions. Migration, new villages and changes of
# allegiance can all change the audience before the actual lessons take place.
func _audience(so: Dictionary, home: Dictionary, choice: int) -> String:
	map_points = []
	if home.is_empty():
		return ""
	var reachable := 0
	var ready := 0
	var nearby := []
	for g in so.groups:
		var angle: float = home.direction.angle_to(g.direction)
		if g.people != home.people and (choice >= 3 or angle > so.teaching_angle):
			continue
		reachable += 1
		var fit: bool = g.farming and g.home == 3 and (choice != 1 or g.on_river)
		if fit:
			ready += 1
		var label := "Birthplace" if g.id == home.id else ("Age 32" if g.people == home.people else "Age 52")
		if choice >= 3:
			label = "Gather here" if g.id == home.id else "Shares the rite"
		elif g.practices & (1 << choice):
			label += "  /  In use"
		elif fit:
			label += "  /  Ready"
		elif choice == 1 and not g.on_river:
			label += "  /  No river"
		else:
			label += "  /  Needs fields"
		nearby.append({"id": g.id, "parent": home.id if g.id != home.id else -1,
			"name": label, "chosen": g.id == home.id, "direction": main.society_view.village_site(g),
			"lit": false, "lost": false, "risk": false, "angle": angle, "teaching": true})
	nearby.sort_custom(func(a, b): return a.angle < b.angle)
	map_points = nearby.slice(0, 12)
	if choice >= 3:
		return "The rite reaches %d communities today." % reachable
	return "Today, %d of %d communities in reach could use the work." % [ready, reachable]


func refresh(so: Dictionary) -> void:
	var i := _choice.selected
	var key := [so.season, so.acumen, _group, i]
	if key == _key:
		return
	_key = key
	for j in _models.size():
		_models[j].visible = j == [0, 1, 0, 2, 2][i]
	_view.render_target_update_mode = SubViewport.UPDATE_ONCE
	var g := _current(so)
	_target.text = "No community here. Browse for another home."
	if not g.is_empty():
		_target.text = "%s\n%s people  ·  %s  ·  %s stored" % [EonFilm._sentence(g.place),
			Part2Hud.num(g.population), "Farming" if g.farming else "No fields", Part2Hud.months(g.stores_years)]
	_effects.text = EFFECTS[i] + " " + _audience(so, g, i)
	if i < 3:
		_effects.text += "\nAt 16 they teach at home, at 32 across their people, at 52 within 600 km of their birthplace. The map shows today's homes."
	_spend.text = "%s  ·  %d Acumen" % ["Begin a life" if i < 3 else "Hold rite", so.costs[i]]
	_spend.disabled = g.is_empty() or not (int(g.inspire) & (1 << i))
	_terms.text = "Keep a promise or feed a generation for +%d Acumen. Beat both Third Path forecasts for +1." % so.acumen_reward
	if so.acumen >= so.costs[i] and _spend.disabled and not g.is_empty():
		_terms.text = "A Great Person already lives here." if i < 3 else "This people already holds that belief."
	var using_now := [0, 0, 0]
	for community in so.groups:
		for practice in 3:
			if community.practices & (1 << practice):
				using_now[practice] += 1
	for child in _archive.get_children():
		_archive.remove_child(child)
		child.queue_free()
	if not so.lives.is_empty():
		_archive.add_child(UiTheme.heading("Great People"))
	for n in range(so.lives.size() - 1, -1, -1):
		var life: Dictionary = so.lives[n]
		var age := "Age %d" % life.age if life.age < 72 else "Born %d years ago" % life.age
		_archive.add_child(UiTheme.button("%s   ·   %s" % [life.name, age], main.show_problem.bind(life.direction)))
		_archive.add_child(UiTheme.note("%s at %s. Taught %d communities. %d show the practice worldwide today." %
			[NAMES[life.calling], life.place, life.taught, using_now[life.calling]]))
