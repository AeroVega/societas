# What the experimental model of early peoples is doing (sim/dawn.h, docs/sprints/dawn-of-peoples.md), for a
# playtest: a panel that says how people live and why some of them left, and marks on the map for every community
# and the way it came. It shows itself only in an experimental world, which it names as one; in the game's own
# worlds it draws nothing and says nothing.
class_name DawnView
extends Control

const WIDTH := 392.0
const REFRESH_MS := 600
const HOMES := ["on the move", "in camps", "in camps lived in all year", "in villages"]
const HOME_NOW := ["On the move, with no camp of their own", "A camp they come and go from", "A camp they live in all year", "A lasting village"]
const LIVINGS := ["gathering", "fishing", "herding", "some gardens", "farming"]
const FOODS := ["hunting and gathering", "fishing", "herds", "fields"]
const LIVING_NOW := ["what they gather and hunt", "the water", "their herds", "the wild, and gardens beside it", "their fields"]
const COLOURS := [Color(0.60, 0.86, 0.45), Color(0.40, 0.78, 1.0), Color(1.0, 0.62, 0.72), Color(0.93, 0.90, 0.45), Color(1.0, 0.66, 0.25)]
const REASONS := ["short of food at home", "a place of their own", "better ground", "not all in one place", "to see beyond"]
const REASON_IDS := ["pressure", "autonomy", "opportunity", "resilience", "exploration"]
const COSTS := ["the journey", "what they were not sure of", "what they had built"]
const STAYS := ["too few to part", "parted lately", "no food for the way", "no free place would feed them", "content where they are"]
const NEAREST_MARKS := 0.02   # planet radii from the ground: closer than this the settlements speak for themselves

var main: Node
var view := {}
var _box: PanelContainer
var _body: VBoxContainer
var _fold: Button
var _summary: RichTextLabel
var _near: RichTextLabel
var _news: RichTextLabel
var _marks_on := true
var _marks: MeshInstance3D
var _mesh := ArrayMesh.new()
var _vertices := PackedVector3Array()
var _colours := PackedColorArray()
var _drawn := ""
var _lift := 0.0035   # planet radii above the ground as it is drawn
var _shown_ms := 0
var _planet := -1
var _next := 0


func setup(main_node: Node) -> void:
	main = main_node
	name = "DawnView"
	theme = Game.theme
	visible = false
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_box = PanelContainer.new()
	_box.custom_minimum_size.x = WIDTH
	_box.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_box.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_box.offset_right = -GameShell.EDGE
	_box.offset_top = GameShell.BAR + GameShell.EDGE
	add_child(_box)
	var all := VBoxContainer.new()
	all.add_theme_constant_override("separation", 6)
	_box.add_child(all)
	var head := HBoxContainer.new()
	all.add_child(head)
	var title := ShellTheme.label("Experimental: early peoples", ShellTheme.SECTION, UiTheme.WARN, ShellTheme.bold(), false)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	_fold = UiTheme.button("Hide", func():
		_body.visible = not _body.visible
		_fold.text = "Hide" if _body.visible else "Show"
		_shown_ms = 0
		_box.reset_size())
	_fold.focus_mode = Control.FOCUS_NONE
	head.add_child(_fold)
	_body = VBoxContainer.new()
	_body.add_theme_constant_override("separation", 8)
	all.add_child(_body)
	_summary = _text()
	var row := HBoxContainer.new()
	_body.add_child(row)
	var marks := CheckBox.new()
	marks.text = "Marks on the map"
	marks.tooltip_text = "A mark for each community, coloured by what it lives from, and a line to where its people came from"
	marks.button_pressed = true
	marks.focus_mode = Control.FOCUS_NONE
	marks.toggled.connect(func(on: bool):
		_marks_on = on
		_shown_ms = 0)
	row.add_child(marks)
	var next := UiTheme.button("Next founding", _go_to_founding)
	next.tooltip_text = "Goes to the communities founded lately, the newest first"
	next.focus_mode = Control.FOCUS_NONE
	row.add_child(next)
	var visit := UiTheme.button("Visit", func():
		var g: Dictionary = main.sim.get_group(int(view.get("nearest", {}).get("id", -1)))
		if not g.is_empty():
			main.travel.to_town(g))
	visit.tooltip_text = "Goes down to the community nearest the middle of the view"
	visit.focus_mode = Control.FOCUS_NONE
	row.add_child(visit)
	_near = _text()
	_news = _text()
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	mat.disable_fog = true
	mat.render_priority = 20   # over the clouds
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_marks = MeshInstance3D.new()
	_marks.name = "DawnMarks"
	_marks.mesh = _mesh
	_marks.material_override = mat
	_marks.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_marks.extra_cull_margin = 4.0
	_marks.visible = false
	main.world_root.add_child(_marks)


func _text() -> RichTextLabel:
	var l := RichTextLabel.new()
	l.bbcode_enabled = true
	l.fit_content = true
	l.scroll_active = false
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	l.custom_minimum_size.x = WIDTH - 24.0
	l.add_theme_font_size_override("normal_font_size", ShellTheme.SMALL)
	l.add_theme_font_size_override("bold_font_size", ShellTheme.SMALL)
	l.add_theme_color_override("default_color", ShellTheme.TEXT)
	_body.add_child(l)
	return l


func _process(_delta: float) -> void:
	var here: bool = main.state.get("has_planet", false) and main.state.get("locked", false) and not main.state.get("busy", false)
	if not here:
		visible = false
		_marks.visible = false
		return
	if Time.get_ticks_msec() - _shown_ms < REFRESH_MS:
		return
	_shown_ms = Time.get_ticks_msec()
	if int(main.state.get("planet_serial", -1)) != _planet:
		_planet = int(main.state.get("planet_serial", -1))
		_drawn = ""
		_next = 0
	view = main.sim.get_dawn_view(main.rig.target.normalized(), -1.0, 6)
	visible = view["on"] and not main.interface_hidden
	_marks.visible = view["on"] and _marks_on and main.rig.dist > NEAREST_MARKS
	if not view["on"]:
		return
	# Beside the game's own page, not over it.
	_box.offset_right = -GameShell.EDGE - main.ui.shell.covered()
	_box.offset_left = _box.offset_right - WIDTH
	if _marks.visible:
		_draw_marks()
	if visible and _body.visible:
		_tell()


# --- What it says -------------------------------------------------------------------------------------

static func many(n: int, one: String, more: String) -> String:
	return "%s %s" % [_n(n), one if n == 1 else more]


static func _n(v: float) -> String:
	var s := str(int(roundf(v)))
	var out := ""
	for i in s.length():
		if i > 0 and (s.length() - i) % 3 == 0:
			out += ","
		out += s[i]
	return out


static func _pct(v: float) -> String:
	return "%d%%" % int(roundf(100.0 * v))


# "a (12), b (3)", the most first, without the empty ones.
static func _ranked(names: Array, counts: PackedFloat64Array) -> String:
	var order := range(names.size()).filter(func(i: int) -> bool: return counts[i] >= 0.5)
	order.sort_custom(func(a: int, b: int) -> bool: return counts[a] > counts[b])
	return ", ".join(order.map(func(i: int) -> String: return "%s (%s)" % [names[i], _n(counts[i])]))


func _tell() -> void:
	var people := maxf(float(view["people"]), 1.0)
	var lines := PackedStringArray()
	lines.append("%s people in %s" % [_n(people), many(view["dirs"].size(), "community", "communities")])
	var homes := PackedStringArray()
	for i in 4:
		if view["homes"][i] > 0.0:
			homes.append("%s %s" % [_pct(view["home_people"][i] / people), HOMES[i]])
	lines.append("People: " + ", ".join(homes))
	var lives := PackedStringArray()
	for i in 5:
		if view["livings"][i] > 0.0:
			lives.append("[color=#%s]■[/color] %s %s" % [COLOURS[i].to_html(false), LIVINGS[i], _n(view["livings"][i])])
	lines.append("Communities by living: " + "  ".join(lives))
	var why := _ranked(REASONS, view["reasons"])
	lines.append("Why people founded new ones: " + (why if why != "" else "nobody has yet"))
	var stayed := _ranked(STAYS, view["stayed"])
	if stayed != "":
		lines.append("Why others stayed, each year: " + stayed)
	_summary.text = "\n".join(lines)
	_near.text = "\n".join(_community(view.get("nearest", {})))
	var news := PackedStringArray(["[b]Lately, anywhere[/b]"])
	for e: Dictionary in view["news"]:
		news.append(sentence(e))
	_news.text = "\n".join(news)


func _community(n: Dictionary) -> PackedStringArray:
	var out := PackedStringArray()
	if n.is_empty():
		return out
	out.append("[b]Nearest the view: %s[/b]" % _name(n["place"]))
	out.append("%s, %s people. They live from %s." % [HOME_NOW[n["how"]], _n(n["people"]), LIVING_NOW[n["living"]]])
	var food := PackedStringArray()
	for i: int in [1, 0, 2, 3]:
		if n["food"][i] >= 0.005:
			food.append("%s %s" % [_pct(n["food"][i]), FOODS[i]])
	out.append("Last year's food: %s." % ", ".join(food))
	out.append("The country in reach could feed %s by hunting and gathering, %s by fishing%s." % [_n(n["offers"][0]), _n(n["offers"][1]),
		", %s from herds" % _n(n["offers"][2]) if n["offers"][2] >= 0.5 else ""])
	out.append("A year here gives %s of the food they need; %s of a year's food in store.%s" % [_pct(n["fed"]), _pct(n["stores"]),
		" They remember bad years." if n["lean"] >= 0.1 else ""])
	out.append("Lasting houses and stores: %s built. Work in fields and gardens: %s." % [_pct(n["built"]), _pct(n["fields"])])
	out.append("Want a place of their own: %s. Ready to go and see: %s. Mean to stay all year: %s." % [_pct(n["tension"]), _pct(n["bent"]), _pct(n["stay"])])
	var scouts := float(n["scouts_back"])
	out.append("They know of %s elsewhere%s." % [many(n["known"], "place", "places"), "; four are out looking" if scouts >= 0.0 else ""])
	for e: Dictionary in n["history"]:
		out.append(sentence(e, true))
	return out


static func _name(place: String) -> String:
	return ShellPage.sentence(place) if place != "" else "A place now gone"


# One event, in a line; `full` adds what weighed for and against a founding.
static func sentence(e: Dictionary, full := false) -> String:
	var who := _name(e["place"])
	var other: String = e["other"] if e["other"] != "" else "a place now gone"
	var n := many(int(roundf(e["people"])), "person", "people")
	var said := ""
	match String(e["what"]):
		"founded":
			said = "%s left %s to found %s%s: %s" % [n, who, other, " across the water" if e["sea"] else "", REASONS[REASON_IDS.find(e["reason"])]]
			if full:
				said += " (%s; against it %s)" % [_weights(REASONS, e["reasons"]), _weights(COSTS, e["costs"])]
		"moved": said = "%s moved camp" % who
		"gave_up": said = "%s left their village and began again as a camp" % who
		"scouts_home": said = "Scouts came home to %s with %s to tell of" % [who, many(int(e["food"]), "place", "places")]
		"scouts_lost": said = "Four who went out from %s to look were not seen again" % who
		"rejoined": said = "The last %s of %s went to live with kin at %s" % [n, who, other]
		"ended": said = "Nobody is left at %s" % who
		"helped": said = "%s sent food to hungry kin at %s" % [who, other]
		"village": said = "%s has become a lasting village" % who
		"unsettled": said = "%s lets its houses go, and lives by camps again" % who
		"gardens": said = "The first gardens at %s" % who
		"farming": said = "Half the work of %s is in its fields" % who
		"gardens_left": said = "%s has given up its gardens" % who
	return "[color=#%s]%d[/color]  %s" % [UiTheme.MUTED.to_html(false), Game.part2_year(float(e["years"])), said]


static func _weights(names: Array, values: PackedFloat64Array) -> String:
	var order := range(names.size()).filter(func(i: int) -> bool: return values[i] >= 0.02)
	order.sort_custom(func(a: int, b: int) -> bool: return values[a] > values[b])
	return ", ".join(order.map(func(i: int) -> String: return "%s %.2f" % [names[i], values[i]])) if not order.is_empty() else "nothing much"


func _go_to_founding() -> void:
	var found: Array = main.sim.get_dawn_view(main.rig.target.normalized(), -1.0, 400)["news"].filter(
		func(e: Dictionary) -> bool: return e["what"] == "founded")
	if found.is_empty():
		main.ui.flash("Nobody has founded a new community yet. Let some years pass.")
		return
	main.rig.fly_to(found[_next % found.size()]["to"], 0.05)
	_next += 1


# --- The marks on the map -------------------------------------------------------------------------------

func _draw_marks() -> void:
	# In steps, so that a slow approach does not rebuild them all the time.
	var from := pow(1.15, roundf(log(main.rig.dist) / log(1.15)))
	var size := clampf(from * 0.005, 0.00015, 0.003)
	_lift = clampf(from * 0.01, 0.0002, 0.0035)
	var key := "%s|%f|%.2f" % [hash([view["dirs"], view["lives"], view["how"], view["links"]]), size, main.globe.exaggeration_now]
	if key == _drawn:
		return
	_drawn = key
	_mesh.clear_surfaces()
	var dirs: PackedVector3Array = view["dirs"]
	if dirs.is_empty():
		return
	var links: PackedVector3Array = view["links"]
	# Sample the marks and all the ribbons against the same terrain snapshot.
	var samples := dirs.duplicate()
	var ends := PackedInt32Array()
	ends.append(samples.size())
	for i in links.size() / 2:
		var a := links[2 * i]
		var b := links[2 * i + 1]
		var angle := a.angle_to(b)
		if angle >= 1e-5:
			var steps := clampi(int(angle / 0.004) + 1, 1, 40)
			for k in steps + 1:
				samples.append(a.slerp(b, float(k) / steps))
		ends.append(samples.size())
	# The globe's drawn relief keeps the marks above hills.
	var ground: PackedVector3Array = main.sim.surface_points(Vector3.UP, 0.0, samples, main.globe.exaggeration_now, false, _lift)
	if ground.size() != samples.size():
		_drawn = ""
		return
	for i in links.size() / 2:
		if ends[i] < ends[i + 1]:
			var side := links[2 * i].cross(links[2 * i + 1]).normalized() * (size * 0.16)
			_ribbon(ground, ends[i], ends[i + 1] - ends[i] - 1, side)
	var lives: PackedInt32Array = view["lives"]
	var how: PackedInt32Array = view["how"]
	for i in dirs.size():
		_mark(ground[i], size, COLOURS[lives[i]], how[i])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = _vertices
	arrays[Mesh.ARRAY_COLOR] = _colours
	_mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_vertices.clear()
	_colours.clear()


# From the parent (faint) to the daughter (bright), over the ground between.
func _ribbon(ground: PackedVector3Array, start: int, steps: int, side: Vector3) -> void:
	for k in steps:
		var t0 := float(k) / steps
		var t1 := float(k + 1) / steps
		var p := ground[start + k]
		var q := ground[start + k + 1]
		var c0 := Color(1.0, 0.96, 0.86, 0.12 + 0.55 * t0)
		var c1 := Color(1.0, 0.96, 0.86, 0.12 + 0.55 * t1)
		_triangle(p - side, c0, p + side, c0, q + side, c1)
		_triangle(p - side, c0, q + side, c1, q - side, c1)


# A village is a full square, a camp lived in all year a hollow one, a camp a tent and a band on the move a small one.
func _mark(ground: Vector3, size: float, colour: Color, how: int) -> void:
	var up := ground.normalized()
	var east := (Vector3.UP.cross(up) if absf(up.y) < 0.99 else Vector3.RIGHT).normalized()
	var north := up.cross(east)
	var at := ground + up * _lift * 0.15
	var dark := Color(0.05, 0.04, 0.03, 0.9)
	if how >= 2:
		_square(at, east, north, size * 1.3, dark)
		_square(at + up * _lift * 0.05, east, north, size, colour)
		if how == 2:
			_square(at + up * _lift * 0.1, east, north, size * 0.5, dark)
		return
	var s := size * (1.25 if how == 1 else 0.85)
	_triangle(at + north * s * 1.5, dark, at - north * s * 1.0 - east * s * 1.5, dark, at - north * s * 1.0 + east * s * 1.5, dark)
	at += up * _lift * 0.05
	_triangle(at + north * s, colour, at - north * s * 0.72 - east * s, colour, at - north * s * 0.72 + east * s, colour)


func _square(at: Vector3, east: Vector3, north: Vector3, s: float, c: Color) -> void:
	_triangle(at - east * s - north * s, c, at + east * s - north * s, c, at + east * s + north * s, c)
	_triangle(at - east * s - north * s, c, at + east * s + north * s, c, at - east * s + north * s, c)


func _triangle(a: Vector3, ca: Color, b: Vector3, cb: Color, c: Vector3, cc: Color) -> void:
	_vertices.append(a)
	_vertices.append(b)
	_vertices.append(c)
	_colours.append(ca)
	_colours.append(cb)
	_colours.append(cc)
