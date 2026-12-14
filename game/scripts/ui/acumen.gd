# Spend at a living community. The simulation checks its identity again on receipt.
extends VBoxContainer

const NAMES := ["Keeper of grain", "River engineer", "Maker of ploughs", "Lean years", "Guest right",
	"Council speaker", "River oracle", "Fish curer", "Interpreters", "Reconciliation"]
const BIRTHS := [0, 1, 2, 5, 6, 7]
const EFFECTS := [
	"Raise granaries. Settled farmers can store 30% more grain and lose less to spoilage.",
	"Build canals and banks. River farms gain land and can avert up to 55% of losses from floods and low water.",
	"Teach the plough. Farmers can work 25% more land per hand and open heavy soils.",
	"The whole people begin keeping more in reserve. Hunger teaches them to build granaries faster.",
	"The whole people honour peaceful guests. They become slower to raid or fight trading partners.",
	"A speaker rallies neighbours to pool labour. Councils and canals can emerge where cooperation was weak.",
	"A river oracle makes flood memory sacred. The people learn waterworks faster after floods.",
	"Teach drying and smoking. River, lake and coastal villages can lose up to 70% less fish to spoilage.",
	"Teach a shared trading language to peaceful neighbours. Knowledge crosses language barriers more easily.",
	"Forgive old grievances on both sides of every peaceful contact. Existing wars continue.",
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
var _find: Button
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
		_choice.add_item(("Birth  ·  " if i in BIRTHS else "Envoys  ·  " if i >= 8 else "Rite  ·  ") + NAMES[i])
	_choice.item_selected.connect(func(_i): refresh(main.state.society))
	add_child(_choice)
	_find = UiTheme.button("Find a community", _find_home)
	add_child(_find)
	add_child(_effects)
	_spend = UiTheme.button("", _apply)
	_spend.add_theme_color_override("font_color", Color("ffce83"))
	add_child(_spend)
	add_child(_terms)
	add_child(_archive)


func begin(cell: int) -> void:
	_key.clear()
	var so: Dictionary = main.state.society
	for g in main.groups():
		if g.cell == cell:
			_group = g.id
			break
	if _current().is_empty() and not main.groups().is_empty():
		_group = main.groups().front().id
	refresh(so)
	_visit()


func _current() -> Dictionary:
	return main.sim.get_group(_group)


func pick(direction: Vector3) -> bool:
	if not is_visible_in_tree() or main.weather_tool >= 0:
		return false
	var cell: int = main.sim.cell_at(direction)
	for g in main.groups():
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
	if main.groups().is_empty():
		return
	var index := 0
	for i in main.groups().size():
		if main.groups()[i].id == _group:
			index = i
			break
	select_home(main.groups()[posmod(index + step, main.groups().size())].id)


func _visit() -> void:
	var g := _current()
	if not g.is_empty():
		main.show_problem(g.direction)
		main.globe.set_selected(g.cell)
		if (main.region_view.close or (main.locked() and main.sim.knows_place(g.direction))) and map_points.size() > 1:
			var radius: float = map_points.back().angle
			main.frame_family(g.direction, minf(radius, 0.06))


func _apply() -> void:
	main.sim.inspire(_group, _choice.selected)
	_spend.disabled = true
	_key.clear()


# Show the reach under current conditions. Migration, new villages and changes of
# allegiance can all change the audience before the actual lessons take place.
static func _in_use(g: Dictionary, action: int) -> bool:
	if action == 5:
		return g.council
	if action == 6:
		return bool(g.beliefs & 1)
	return bool(g.practices & (1 << (4 if action == 7 else action)))


static func _fits(g: Dictionary, action: int) -> bool:
	if action == 7:
		return g.home == 3 and (g.on_river or g.fishing_water)
	if action in [0, 1, 2]:
		return g.farming and g.home == 3 and (action != 1 or g.on_river)
	return true


# Cycle through homes that could benefit today. A future village is still a valid
# manual choice, and no suggested location spends the player's reward.
func _find_home() -> void:
	var so: Dictionary = main.state.society
	var action := _choice.selected
	var sites := []
	for g in main.groups():
		if not (int(g.inspire) & (1 << action)):
			continue
		if action in BIRTHS and (not _fits(g, action) or _in_use(g, action)):
			continue
		sites.append(g.id)
	if sites.is_empty():
		main.ui.flash("No new beneficiaries here this season")
		return
	select_home(sites[(sites.find(_group) + 1) % sites.size()])


func _audience(so: Dictionary, home: Dictionary, choice: int) -> String:
	map_points = []
	if home.is_empty():
		return ""
	var partners := {}
	if choice >= 8:
		for link in so.contacts:
			if home.people in [link.a, link.b] and (link.missions & (1 << choice)):
				partners[link.a if link.b == home.people else link.b] = true
	var reachable := 0
	var ready := 0
	var nearby := []
	for g in main.groups():
		var angle: float = home.direction.angle_to(g.direction)
		if choice >= 8:
			if not partners.has(g.people) and g.id != home.id:
				continue
		elif g.people != home.people and (choice not in BIRTHS or angle > so.teaching_angle):
			continue
		reachable += 1
		var fit := _fits(g, choice)
		if fit and choice in BIRTHS and not _in_use(g, choice):
			ready += 1
		var label := "Birthplace" if g.id == home.id else ("Age 32" if g.people == home.people else "Age 52")
		if choice in [5, 6] and g.people == home.people and g.id != home.id:
			label = "Age 16"
		if choice >= 8:
			label = "Envoys" if g.id == home.id else "Partner"
		elif choice not in BIRTHS:
			label = "Gather here" if g.id == home.id else "Shares the rite"
		elif _in_use(g, choice):
			label += "  /  In use"
		elif fit:
			label += "  /  Ready"
		elif choice == 7:
			label += "  /  Needs fishing village"
		elif choice == 1 and not g.on_river:
			label += "  /  No river"
		else:
			label += "  /  Needs fields"
		nearby.append({"id": g.id, "parent": home.id if g.id != home.id else -1,
			"name": label, "chosen": g.id == home.id, "direction": main.society_view.village_site(g),
			"lit": false, "lost": false, "risk": false, "angle": angle, "teaching": true})
	nearby.sort_custom(func(a, b): return a.angle < b.angle)
	map_points = nearby.slice(0, 12)
	if choice >= 8:
		return "One neighbouring people can take part." if partners.size() == 1 else "%d neighbouring peoples can take part." % partners.size()
	if choice not in BIRTHS:
		return "The rite reaches %d communities today." % reachable
	return "Today, %d of %d communities in reach could take up this work." % [ready, reachable]


func refresh(so: Dictionary) -> void:
	var i := _choice.selected
	var key := [so.season, so.acumen, _group, i, so.lives.map(func(l): return l.name)]   # a rename shows at once
	if key == _key:
		return
	_key = key
	for j in _models.size():
		_models[j].visible = j == [0, 1, 0, 2, 2, 2, 1, 1, 2, 2][i]
	_view.render_target_update_mode = SubViewport.UPDATE_ONCE
	var g := _current()
	_target.text = "No community here. Browse for another home."
	if not g.is_empty():
		_target.text = "%s\n%s people  ·  %s  ·  %s stored" % [EonFilm._sentence(g.place),
			Part2Hud.num(g.population), "Farming" if g.farming else "No fields", Part2Hud.months(g.stores_years)]
	_effects.text = EFFECTS[i] + " " + _audience(so, g, i)
	_find.text = "Find a peaceful contact" if i >= 8 else "Find a new audience"
	_find.disabled = so.acumen < so.costs[i]
	if i in [5, 6]:
		_effects.text += "\nAt 16 they influence their whole people. At 32 they renew that work. At 52 they reach peoples within 600 km of their birthplace."
	elif i in BIRTHS:
		_effects.text += "\nAt 16 they teach at home, at 32 across their people, at 52 within 600 km of their birthplace. The map shows today's homes."
	_spend.text = "%s  ·  %d Acumen" % ["Begin a life" if i in BIRTHS else "Send envoys" if i >= 8 else "Hold rite", so.costs[i]]
	_spend.disabled = g.is_empty() or not (int(g.inspire) & (1 << i))
	_terms.text = "Keep a promise or feed a generation for +%d Acumen. Beat both Third Path forecasts for +1." % so.acumen_reward
	if so.acumen >= so.costs[i] and _spend.disabled and not g.is_empty():
		_terms.text = "A Great Person already lives here." if i in BIRTHS else "This people already holds that belief."
		if i >= 8:
			_terms.text = "No peaceful neighbour needs this intervention."
	var using_now := {}
	for action in BIRTHS:
		using_now[action] = 0
	for community in main.groups():
		for practice in BIRTHS:
			if _in_use(community, practice):
				using_now[practice] += 1
	for child in _archive.get_children():
		_archive.remove_child(child)
		child.queue_free()
	if not so.lives.is_empty():
		_archive.add_child(UiTheme.heading("Great People"))
	for n in range(so.lives.size() - 1, -1, -1):
		var life: Dictionary = so.lives[n]
		var age := "Age %d" % life.age if life.age < 72 else "Born %d years ago" % life.age
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		var visit := UiTheme.button("%s   ·   %s" % [life.name, age], main.show_problem.bind(life.direction))
		visit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(visit)
		# Towns and Cities: the player may rename a Great Person, as a place or a people.
		row.add_child(UiTheme.button("Rename", main.rename_thing.bind({"kind": 4, "id": int(life.get("index", n)),
			"where": life.direction, "name": String(life.name), "what": "%s, %s at %s" % [life.name, NAMES[life.calling].to_lower(), life.place]})))
		_archive.add_child(row)
		_archive.add_child(UiTheme.note("%s at %s. %d %s. %d communities show this tradition today." %
			[NAMES[life.calling], life.place, life.taught, "gatherings" if life.calling in [5, 6] else "communities taught", using_now[life.calling]]))
