# The title's mark. Whole, it is the owner's picture. In the splash it is put together from its own
# parts, all at once: the hills engrave themselves, the planets run round their orbits and draw
# them, the tree grows from a shoot and opens leaf by leaf, two houses are built stone by stone,
# the river comes down its bed and the name is poured. tools/emblem_parts.py cuts the parts out of
# the picture; every one of them ends exactly where it was cut, so the last frame is the picture.
#
# Every frame is a function of `t` alone.
class_name Emblem
extends Control

const LENGTH := 6.0          # seconds from black to the whole mark
const WHOLE_AT := 5.15       # everything is in its place: the whole picture takes over
const PARTS := "res://assets/branding/emblem_parts.json"
const PICTURE := "res://assets/branding/emblem.png"
const IDS := "res://assets/branding/emblem_ids.png"
const RATIO := 1077.0 / 900.0

const LAND_S := 1.5
const RIVER_FROM := 0.75
const RIVER_TO := 4.1
const ORBIT_FROM := 0.25
const ORBIT_TO := 5.05
const TREE_FROM := 0.5
const TREE_S := 2.5          # from the root to the farthest twig
const HOUSE_FROM := 0.85
const NAME_FROM := 2.3
# How far each planet runs before it stops, in degrees: once or twice round, and on to its place.
const RUN: Array[float] = [503.0, 442.0, 872.0]

enum { LEAF, BUSH, BLOCK, FITTING, LETTER }

var t := LENGTH:
	set(value):
		t = value
		_show()
var gleam := -1.0:
	set(value):
		gleam = value
		_whole.material.set_shader_parameter("gleam", value)

var _whole: TextureRect
var _making: Control           # everything below: there only while the mark is being made
var _orbits: TextureRect
var _planets: Array[TextureRect] = []
var _ground: TextureRect
var _loose: Control            # what stands behind the hills
var _name: Control             # and the letters, before them
var _data: Dictionary
var _size: Vector2
var _nodes := []               # the tree's joints: at, half width, parent, start
var _parts := []
var _letters := []


func _init() -> void:
	mouse_filter = MOUSE_FILTER_IGNORE
	_whole = _picture(PICTURE, "emblem")
	add_child(_whole)


# Makes the parts ready. Without this the mark is only ever whole.
func prepare() -> void:
	var json = JSON.parse_string(FileAccess.get_file_as_string(PARTS))
	if not json is Dictionary:
		push_warning("The emblem's parts are missing: the mark appears whole.")
		return
	_data = json
	_size = Vector2(_data.size[0], _data.size[1])
	_making = Control.new()
	_making.mouse_filter = MOUSE_FILTER_IGNORE
	_making.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	add_child(_making)
	_orbits = _picture("res://assets/branding/emblem_arcs.png", "emblem_orbits")
	_making.add_child(_orbits)
	var rings := []
	for r in _data.rings:
		rings.append(Vector4(r[0], r[1], r[2], r[3]))
	_orbits.material.set_shader_parameter("rings", rings)
	for p in _data.planets:
		var disc := _picture(PICTURE, "emblem_planet")
		disc.set_anchors_preset(PRESET_TOP_LEFT)
		disc.material.set_shader_parameter("middle", Vector2(p.at[0], p.at[1]))
		disc.material.set_shader_parameter("radius", p.radius)
		disc.material.set_shader_parameter("ids", load(IDS))
		_making.add_child(disc)
		_planets.append(disc)
	_loose = _pieces(_draw_loose)
	_ground = _picture(PICTURE, "emblem_ground")
	_ground.material.set_shader_parameter("ids", load(IDS))
	_ground.material.set_shader_parameter("flow", load("res://assets/branding/emblem_flow.png"))
	_making.add_child(_ground)
	_name = _pieces(_draw_name)
	_plan()
	_show()


func _picture(path: String, shader: String) -> TextureRect:
	var r := TextureRect.new()
	r.texture = load(path)
	r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	r.stretch_mode = TextureRect.STRETCH_SCALE
	r.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	r.mouse_filter = MOUSE_FILTER_IGNORE
	r.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	var m := ShaderMaterial.new()
	m.shader = load("res://assets/shaders/opening/%s.gdshader" % shader)
	r.material = m
	return r


func _pieces(draw_them: Callable) -> Control:
	var c := Control.new()
	c.mouse_filter = MOUSE_FILTER_IGNORE
	c.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	c.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	var m := ShaderMaterial.new()
	m.shader = load("res://assets/shaders/opening/emblem_parts.gdshader")
	m.set_shader_parameter("ids", load(IDS))
	c.material = m
	c.draw.connect(draw_them)
	_making.add_child(c)
	return c


# When each part comes, and from where.
func _plan() -> void:
	var chance := RandomNumberGenerator.new()
	chance.seed = 7
	var longest := 1.0
	for n in _data.nodes:
		longest = maxf(longest, n[4])
	for n in _data.nodes:
		_nodes.append({"at": Vector2(n[0], n[1]), "half": n[2], "from": int(n[3]), "along": n[4], "start": TREE_FROM + TREE_S * pow(n[4] / longest, 1.1),
			"before": false, "after": false})
	for l in _data.links:
		_nodes[int(l[0])].after = true
		_nodes[int(l[1])].before = true
	var rest := PackedVector2Array(_nodes.map(func(n): return n.at))
	for i in _nodes.size():
		_nodes[i].across = _across(i, rest)
	# A house goes up from the ground: its walls, then what is let into them, the roof from the
	# eaves to the ridge, and the chimney.
	var low := {}
	var high := {}
	for p in _data.parts:
		if p.has("house"):
			var key := "%s%d" % ["roof" if p.kind == "tile" else "wall", p.house]
			low[key] = maxf(low.get(key, 0.0), p.middle[1])
			high[key] = minf(high.get(key, 1e9), p.middle[1])
	for i in _data.parts.size():
		var p: Dictionary = _data.parts[i]
		var id: int = int(_data.first) + i
		var box := Rect2(p.box[0], p.box[1], p.box[2] - p.box[0], p.box[3] - p.box[1])
		var middle := Vector2(p.middle[0], p.middle[1])
		var corners := PackedVector2Array([box.position, Vector2(box.end.x, box.position.y), box.end, Vector2(box.position.x, box.end.y)])
		var plain := Color((id % 64) / 64.0, floorf(id / 64.0) / 64.0, 0.0)
		var part := {"id": plain, "middle": middle, "pivot": middle, "turn": 0.0, "corners": corners,
			"uvs": Transform2D(0.0, Vector2.ONE / _size, 0.0, Vector2.ZERO) * corners, "plain": PackedColorArray([plain, plain, plain, plain])}
		match p.kind:
			"leaf":
				var joint: Dictionary = _nodes[int(p.joint)]
				part.kind = LEAF
				part.joint = int(p.joint)
				part.pivot = Vector2(p.stem[0], p.stem[1])
				part.start = joint.start + 0.30 + 0.004 * joint.at.distance_to(part.pivot) + chance.randf() * 0.22
				part.length = 0.85
				part.turn = chance.randf_range(0.5, 1.1) * (1.0 if chance.randf() < 0.5 else -1.0)
			"bush":
				part.kind = BUSH
				part.pivot = Vector2(p.stem[0], p.stem[1] + 5.0)
				part.start = [1.5, 1.2, 0.95, 1.3, 1.9][int(p.bush)] + 0.012 * maxf(640.0 - p.stem[1], 0.0) + chance.randf() * 0.35
				part.length = 0.8
				part.turn = chance.randf_range(-0.5, 0.5)
			"stone", "tile", "brick":
				part.kind = BLOCK
				var roof: bool = p.kind == "tile"
				var key := "%s%d" % ["roof" if roof else "wall", p.house]
				var up := clampf((low[key] - middle.y) / maxf(low[key] - high[key], 1.0), 0.0, 1.0)
				part.start = HOUSE_FROM + 0.30 * p.house + (1.65 + 1.05 * up if roof else (2.75 + 0.45 * up if p.kind == "brick" else 1.65 * up)) + chance.randf() * 0.16
				part.length = 0.42
				part.off = Vector2(chance.randf_range(-9.0, 9.0), -chance.randf_range(26.0, 46.0))
				part.turn = chance.randf_range(-0.6, 0.6)
			"window", "door":
				part.kind = FITTING
				part.pivot = Vector2(middle.x, box.end.y)
				part.start = HOUSE_FROM + 0.30 * p.house + 1.05
				part.length = 0.6
				part.lit = p.kind == "window"
			"letter":
				part.kind = LETTER
				part.start = NAME_FROM + 0.22 * _letters.size()
				part.length = 1.15
				_letters.append(part)
				continue
		_parts.append(part)
	# What hangs in front of the wood comes after what lies behind it.
	var rank := {LEAF: 0, BUSH: 2, BLOCK: 1, FITTING: 1}
	var order := range(_parts.size())
	order.sort_custom(func(a, b): return rank[_parts[a].kind] * 10000 + a < rank[_parts[b].kind] * 10000 + b)
	_parts = order.map(func(i): return _parts[i])


# --- A moment ---------------------------------------------------------------------------

func _show() -> void:
	if _making == null:
		_whole.modulate.a = 1.0
		return
	var whole := smoothstep(WHOLE_AT, WHOLE_AT + 0.30, t)
	_whole.modulate.a = whole
	_making.visible = whole < 1.0
	if whole >= 1.0:
		return
	var g := _ground.material as ShaderMaterial
	var land := clampf(t / LAND_S, 0.0, 1.0)
	g.set_shader_parameter("land", 1.0 - pow(1.0 - land, 1.7))
	var down := clampf((t - RIVER_FROM) / (RIVER_TO - RIVER_FROM), 0.0, 1.0)
	g.set_shader_parameter("water", -0.02 + 1.18 * lerpf(down, down * down * (3.0 - 2.0 * down), 0.6))
	g.set_shader_parameter("running", 1.0 - smoothstep(RIVER_TO - 0.3, WHOLE_AT, t))
	g.set_shader_parameter("clock", t)
	_show_orbits()
	_loose.queue_redraw()
	_name.queue_redraw()


# Where a planet is on its orbit at an angle, in the picture's points.
func _on_orbit(i: int, angle: float) -> Vector2:
	var r: Array = _data.rings[i]
	var stray: Array = _data.stray[i]
	var k := clampf((rad_to_deg(angle) + 40.0) / 5.0, 0.0, stray.size() - 1.001)
	var off := lerpf(stray[int(k)], stray[int(k) + 1], k - int(k)) / float(r[2])
	return Vector2(r[0] + r[2] * cos(angle) * (1.0 + off), r[1] - r[3] * sin(angle) * (1.0 + off))


func _show_orbits() -> void:
	var m := _orbits.material as ShaderMaterial
	var k := size.y / _size.y
	var drawn := Vector3.ZERO
	var heads := Vector3.ZERO
	var speed := Vector3.ZERO
	for i in 3:
		var p: Dictionary = _data.planets[i]
		var u := clampf((t - ORBIT_FROM - 0.12 * i) / (ORBIT_TO - ORBIT_FROM - 0.12 * i), 0.0, 1.0)
		var left := pow(1.0 - pow(u, 1.25), 2.6)            # of its run
		var gone := deg_to_rad(RUN[i])
		var angle: float = p.angle + gone * left
		# It is drawn on the first round.
		drawn[i] = maxf(angle - TAU * floorf(gone / TAU), -PI * 0.5)
		if u <= 0.0:
			drawn[i] = 10.0
		var here := wrapf(angle, -PI * 0.5, PI * 1.5)
		heads[i] = here
		speed[i] = smoothstep(0.0, 0.10, left) * smoothstep(0.0, 0.04, u)
		var rest := Vector2(p.at[0], p.at[1])
		var at := _on_orbit(i, here) + (rest - _on_orbit(i, p.angle)) * (1.0 - smoothstep(0.0, 0.05, left))
		var disc := _planets[i]
		var half := (float(p.radius) + 2.0) * k
		# The outer two rise and set behind the hills; the inner orbit is open, and its planet
		# comes to light along it.
		var above := smoothstep(0.52, 0.72, sin(here)) if i == 2 else 1.0
		if left < 0.02:
			above = 1.0
		disc.visible = u > 0.0 and above > 0.0
		disc.modulate.a = above
		disc.size = Vector2.ONE * half * 2.0
		disc.position = at * k - Vector2.ONE * half
		disc.material.set_shader_parameter("now", at)
		disc.material.set_shader_parameter("spin", (angle - float(p.angle)) * 1.6)
		disc.material.set_shader_parameter("heat", 0.35 * speed[i])
	m.set_shader_parameter("drawn", drawn)
	m.set_shader_parameter("head", heads)
	m.set_shader_parameter("speed", speed)


static func _out(x: float) -> float:
	x = 1.0 - clampf(x, 0.0, 1.0)
	return 1.0 - x * x * x


# Past its end and back.
static func _spring(x: float) -> float:
	x = clampf(x, 0.0, 1.0) - 1.0
	return 1.0 + 2.4 * x * x * x + 1.4 * x * x


class Sheet:
	var points := PackedVector2Array()
	var colours := PackedColorArray()
	var uvs := PackedVector2Array()
	static var corners := PackedInt32Array()   # the same for every sheet: two triangles a quad

	func paint(on: Control, picture: Texture2D) -> void:
		if points.is_empty():
			return
		@warning_ignore("integer_division")
		var quads := points.size() / 4
		for i in range(corners.size() / 6, quads):
			corners.append_array([i * 4, i * 4 + 1, i * 4 + 2, i * 4, i * 4 + 2, i * 4 + 3])
		RenderingServer.canvas_item_add_triangle_array(on.get_canvas_item(), corners.slice(0, quads * 6), points, colours, uvs, PackedInt32Array(), PackedFloat32Array(), picture.get_rid())


# A part of the picture, turned and stretched about its pivot, with the pivot carried to `to`.
func _place(sheet: Sheet, part: Dictionary, to: Vector2, by: Vector2, turn: float, top: Color, low: Color) -> void:
	var k := size.y / _size.y
	var pose := Transform2D(turn, by * k, 0.0, to * k)
	pose.origin -= pose.basis_xform(part.pivot)
	sheet.points.append_array(pose * (part.corners as PackedVector2Array))
	sheet.uvs.append_array(part.uvs)
	sheet.colours.append_array(PackedColorArray([top, top, low, low]))


# A part that has come to rest, or only sways with its branch.
func _set_down(sheet: Sheet, part: Dictionary, off := Vector2.ZERO) -> void:
	var k := size.y / _size.y
	sheet.points.append_array(Transform2D(0.0, Vector2(k, k), 0.0, off * k) * (part.corners as PackedVector2Array))
	sheet.uvs.append_array(part.uvs)
	sheet.colours.append_array(part.plain)


func _draw_loose() -> void:
	var sheet := Sheet.new()
	# Where the tree's joints are by now: each stretch of wood grows out of the one before it.
	var at := PackedVector2Array()
	var grown := PackedFloat32Array()
	var sway := 1.0 - smoothstep(WHOLE_AT - 1.6, WHOLE_AT - 0.1, t)
	for n in _nodes:
		var g := _out((t - n.start + 0.1) / 1.45)
		grown.append(g)
		if n.from < 0:
			at.append(n.at)
			continue
		var step: Vector2 = (n.at - _nodes[n.from].at) * g
		# Young wood stands up; it leans out as it lengthens. And a little wind.
		var lean: float = (1.0 - g) * clampf(step.x * 0.02, -0.5, 0.5) * -1.0 + sway * 0.05 * sin(t * 2.6 + n.along * 0.018) * n.along / 300.0
		at.append(at[n.from] + step.rotated(lean))
	for p in _parts:
		if p.kind == LEAF:
			_draw_leaf(sheet, p, at)
	_draw_wood(sheet, at, grown)
	for p in _parts:
		if p.kind == LEAF:
			continue
		var u := clampf((t - p.start) / p.length, 0.0, 1.0)
		if u <= 0.0:
			continue
		if u >= 1.0 and not (p.kind == FITTING and p.lit):
			_set_down(sheet, p)
			continue
		var c: Color = p.id
		c.a = 1.0
		match p.kind:
			BUSH:
				var s := maxf(_spring(u), 0.0)
				_place(sheet, p, p.pivot, Vector2(s * (0.6 + 0.4 * u), s), p.turn * (1.0 - _out(u)), c, c)
			BLOCK:
				# It falls into its place, and rings for a moment.
				var fall := u / 0.62
				var left := 1.0 - fall * fall if fall < 1.0 else 0.0
				c.a = lerpf(1.0 / 3.0, 1.0, minf(u * 4.0, 1.0))
				c.b = 0.30 * (1.0 - smoothstep(0.62, 1.0, u)) * smoothstep(0.35, 0.62, u)
				_place(sheet, p, p.middle + p.off * left, Vector2.ONE, p.turn * left, c, c)
			FITTING:
				var s := _out(u)
				c.b = 0.25 * (1.0 - s)
				if p.lit:   # someone is home
					c.b += 0.30 * exp(-pow((t - p.start - 2.3) / 0.35, 2.0))
				_place(sheet, p, p.pivot, Vector2(1.0, s), 0.0, c, c)
	sheet.paint(_loose, _whole.texture)


func _draw_leaf(sheet: Sheet, p: Dictionary, at: PackedVector2Array) -> void:
	var u := clampf((t - p.start) / p.length, 0.0, 1.0)
	if u <= 0.0:
		return
	var joint: Dictionary = _nodes[p.joint]
	if u >= 1.0:
		_set_down(sheet, p, at[p.joint] - joint.at)
		return
	var s := maxf(_spring(u), 0.0)
	var c: Color = p.id
	c.a = 1.0
	c.b = 0.16 * (1.0 - u)
	var pivot: Vector2 = at[p.joint] + (p.pivot - joint.at) * minf(_out(u * 1.4), 1.0)
	_place(sheet, p, pivot, Vector2(s * (0.55 + 0.45 * u), s), p.turn * (1.0 - _out(u)), c, c)


func _draw_wood(sheet: Sheet, at: PackedVector2Array, grown: PackedFloat32Array) -> void:
	var k := size.y / _size.y
	var id := Color(3.0 / 64.0, 0.0, 0.0, 1.0)
	var ids := PackedColorArray([id, id, id, id])
	var across := PackedVector2Array()
	for i in at.size():
		across.append(_across(i, at))
	for l in _data.links:
		var a := int(l[0])
		var b := int(l[1])
		if grown[b] <= 0.01:
			continue
		var na: Dictionary = _nodes[a]
		var nb: Dictionary = _nodes[b]
		# A little wider than the wood itself: emblem_ids.png cuts it to its own edge.
		var ra: float = na.half * 1.15 + 4.0
		var rb: float = nb.half * 1.15 + 4.0
		var ta := ra * _girth(na)
		var tb := rb * _girth(nb)
		var xa := across[a] * ta
		var xb := across[b] * tb
		sheet.points.append_array(PackedVector2Array([(at[a] - xa) * k, (at[a] + xa) * k, (at[b] + xb) * k, (at[b] - xb) * k]))
		sheet.uvs.append_array(PackedVector2Array([(na.at - na.across * ra) / _size, (na.at + na.across * ra) / _size, (nb.at + nb.across * rb) / _size, (nb.at - nb.across * rb) / _size]))
		sheet.colours.append_array(ids)


# How much of its thickness the wood at a joint has.
func _girth(n: Dictionary) -> float:
	var u := clampf((t - n.start + 0.1) / minf(3.3, WHOLE_AT - 0.2 - n.start), 0.0, 1.0)
	return lerpf(0.07, 1.0, u * u * (3.0 - 2.0 * u))


# Square across the wood at a joint, between the stretches that meet there on the same branch.
func _across(i: int, at: PackedVector2Array) -> Vector2:
	var way := Vector2.ZERO
	var here := at[i]
	if _nodes[i].after:
		way += (at[i + 1] - here).normalized()
	if _nodes[i].before:
		way += (here - at[i - 1]).normalized()
	return way.normalized().orthogonal() if way.length_squared() > 1e-6 else Vector2.ZERO


# The name is poured, letter by letter: each fills from its foot, bright where the metal stands.
func _draw_name() -> void:
	var sheet := Sheet.new()
	for p in _letters:
		var u := clampf((t - p.start) / p.length, 0.0, 1.0)
		if u <= 0.0:
			continue
		var fill := u * u * (3.0 - 2.0 * u) * 2.3
		var top: Color = p.id
		var low: Color = p.id
		# Alpha carries how far it has come, -1 to 2: the top runs a whole height behind the foot.
		top.a = clampf((fill - 1.3 + 1.0) / 3.0, 0.0, 1.0)
		low.a = clampf((fill + 1.0) / 3.0, 0.0, 1.0)
		top.b = 0.22 * (1.0 - smoothstep(0.75, 1.0, u))
		low.b = 0.12 * (1.0 - smoothstep(0.55, 1.0, u))
		_place(sheet, p, p.pivot, Vector2.ONE, 0.0, top, low)
	sheet.paint(_name, _whole.texture)
