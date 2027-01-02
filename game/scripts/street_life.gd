# The one place the camera is close to, shown as its people are living it. SimCore.get_street_readings says
# what they are living through (sim/street_life.h: ordinary, thriving, lean, struck or mending, and by what);
# this turns that reading into who is out, where they go, how they carry themselves and what stands about.
# docs/street-life.md has the vocabulary and what each sign rests on.
#
# Nothing here is simulated: each person walks one round between two real spots of the town plan, along its
# streets, over the land as drawn (SimCore.step_street_folk). They move only while time runs, and a change of
# state sends the old crew off and brings the new one out of its doors.
class_name StreetLife
extends Node3D

enum Condition { ORDINARY, THRIVING, LEAN, STRUCK, MENDING }
enum Cause { NONE, DROUGHT, FLOOD, COLD, CROWDING, STORM, RAID, HUNGER }

const REACH_KM := 0.9          # the camera is this close, or the place is left to the plain walkers
const FADE_KM := 0.15
const KEEP_KM := 0.35          # a place keeps the view until another is clearly nearer
const FOLK_SCALE := 1.35       # a little over life, so a posture can be read from a roof's height above
const POLL_S := 0.25
const DWELL_S := 3.0           # a state is shown at least this long, unless a blow falls
const FASTEST := 1.01          # years a second: beyond it a blow is over before anyone could act it out
const SQUARE_M := 26.0         # the open middle, where people pick their way between what stands there
const SQUARE_STEP := 2.5
const STREET_STEP := 6.0
const WATER_CELL := 6.0
const MOST := 72
const LOOKED_AT: PackedVector2Array = [Vector2.ZERO, Vector2(45, 0), Vector2(-45, 0), Vector2(0, 45), Vector2(0, -45)]
const COMING_S := 6.0          # a change of crew is over by then

const P := StreetFolk.Pose
const L := StreetFolk.Load
const PACE := {P.IDLE: 1.6, P.WALK: 1.6, P.RUN: 3.9, P.CARRY: 1.35, P.TRUDGE: 0.75, P.WADE: 1.5, P.HOLD: 1.45}

var main: Node
var view: Node
var drive := -1.0              # as TownActivityView.drive: seconds a frame in a capture
var hidden_for_test := false   # every place left to the plain walkers, for comparing
var focus := -1                # the place shown, or -1
var reading := {}              # what is shown there now
var set_ms := 0.0              # what setting the last scene took
var cart_ways: Array = []      # the ways goods go here, by the streets, for TownActivityView's local carts
var folk := 0                  # how many are drawn

var _clock := 0.0
var _poll := 0.0
var _since := 0.0              # how long the state shown has stood, real seconds
var _set_at := 0.0             # the clock when the scene was set
var _shown := ""
var _town := {}                # its plan (TownDresser.for_street)
var _figures: MultiMeshInstance3D
var _ground: Node3D            # props and water, in metres-true float32 about the site
var _props := {}               # model key -> MultiMeshInstance3D
var _water: MeshInstance3D
var _silt: MeshInstance3D
var _ready_mesh := false
var _still := false
var _last := []                # what the last step was drawn for

# While a scene is set.
var _c: Vector3
var _east: Vector3
var _north: Vector3
var _up: Vector3
var _m: float                  # a metre, in planet radii
var _stood_on := PackedFloat64Array()
var _r0 := 1.0
var _biome := 8
var _net: AStar2D
var _solid: Array = []         # [spot, radius] of what stands round the square
var _routes: Array = []
var _spans := {}               # a route already found, by its two ends
var _actors := PackedFloat32Array()
var _things := {}              # prop key -> Array of [spot, facing, scale]
var _wet_ground := PackedVector2Array()   # open spots the water reached, between the homes
var _level := -1e9             # the flood's height, metres about the site


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "StreetLife"
	_figures = MultiMeshInstance3D.new()
	_figures.name = "Folk"
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = StreetFolk.mesh()
	_figures.multimesh = mm
	_figures.material_override = SceneryAssets.material(main, 8)
	_figures.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	_figures.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	add_child(_figures)
	_ground = Node3D.new()
	_ground.name = "Ground"
	_ground.top_level = true
	add_child(_ground)
	_water = _sheet("Floodwater", 0.0)
	_silt = _sheet("Silt", 1.0)


func _sheet(what: String, silt: float) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.name = what
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/street_water.gdshader")
	mat.set_shader_parameter("silt", silt)
	node.material_override = mat
	node.visible = false
	_ground.add_child(node)
	return node


func clear() -> void:
	if focus < 0 and folk == 0:
		return
	focus = -1
	_town = {}
	reading = {}
	_shown = ""
	folk = 0
	cart_ways = []
	_last = []
	_figures.visible = false
	_figures.multimesh.instance_count = 0
	_ground.visible = false


# Sets the scene afresh from the first moment of its clock, so that a capture shows the same every time.
func start_over() -> void:
	_clock = 0.0
	focus = -1      # as if just come to: no waiting out the state shown
	_poll = 0.0
	_shown = ""


# --- Each frame -----------------------------------------------------------------------

# Which place is shown, and its people a step further on. True while a place is shown.
func update(delta: float) -> bool:
	var places: PlacesView = view.places
	var km: float = view._planet_km()
	var eye: Vector3 = main.rig.eye()
	var gid := _nearest(places, km)
	if gid < 0:
		clear()
		return false
	var running: bool = drive >= 0.0 or main.motion_running()
	var moving: bool = drive >= 0.0 or (running and not UiMotion.reduced())
	var step := drive if drive >= 0.0 else minf(delta, 0.1)
	if moving:
		_clock += step
	_since += step if drive >= 0.0 else delta
	_poll -= step if drive >= 0.0 else delta
	var layout: Dictionary = places.town_layouts[gid]
	var arrived := gid != focus
	if arrived or _poll <= 0.0:
		_poll = POLL_S
		_look(gid, layout, arrived, running, moving, km)
	if focus < 0:
		return false
	var anchor: Vector3 = main.rig.world_origin
	var planes: Array[Plane] = main.rig.frustum()
	var now := [_clock, eye, planes[0] if not planes.is_empty() else Plane(), _shown, anchor]
	if now != _last:
		_last = now
		folk = main.sim.step_street_folk(_figures.multimesh, _clock, km, _biome, eye, planes, CameraCull.TURN_MARGIN, anchor)
		_figures.position = anchor
		_figures.visible = folk > 0
		_ground.position = _about(anchor)
		var fade := FADE_KM / km
		_figures.set_instance_shader_parameter("lod_far", REACH_KM * GraphicsQuality.range_scale() / km)
		_figures.set_instance_shader_parameter("fade_out", fade)
	return true


# The site's ground seen from the floating origin, in double: float32 would put it down 0.4 m out.
func _about(anchor: Vector3) -> Vector3:
	var n := sqrt(float(_c.x) * _c.x + float(_c.y) * _c.y + float(_c.z) * _c.z)
	return Vector3(_c.x / n * _r0 - anchor.x, _c.y / n * _r0 - anchor.y, _c.z / n * _r0 - anchor.z)


# The place nearest what the camera looks at, while the camera is close; the one shown keeps it on a near tie.
# Told by the camera's distance from the ground it looks at: a site is a point on the unit sphere, and the land
# over it is drawn exaggerated, so a place on high ground stands kilometres from its own site.
func _nearest(places: PlacesView, km: float) -> int:
	var reach := REACH_KM * GraphicsQuality.range_scale()
	if hidden_for_test or main.rig.dist * km > reach * 1.2:
		return -1
	var aim: Vector3 = (main.rig.target as Vector3).normalized()
	var best := -1
	var least := 1e9
	for gid: int in places.town_layouts:
		var layout: Dictionary = places.town_layouts[gid]
		if not layout.has("street"):
			continue
		var site: Vector3 = layout.site
		var far := aim.distance_to(site) * km - (KEEP_KM if gid == focus else 0.0)
		if far < least:
			least = far
			best = gid
	return best if least < reach else -1


# Asks what the people are living through, and sets the scene again when that has changed. With reduced motion time
# runs while nobody moves: the scene then changes at once, but no more often.
func _look(gid: int, layout: Dictionary, arrived: bool, running: bool, moving: bool, km: float) -> void:
	var got: Dictionary = main.sim.get_street_readings(PackedInt32Array([gid]))
	if not got.has(gid):
		clear()
		return
	var next := shown_at(got[gid], main.speed_years_per_second() if drive < 0.0 and not main.state.get("paused", true) else 0.0)
	var key := key_of(next)
	var town: Dictionary = layout["street"]
	var moved: bool = _town.is_empty() or not arrived and (town.site != _town.site or absf(float(town.age) - float(_town.age)) > 0.12 * maxf(float(_town.age), 1.0)
		or town.hurt != _town.hurt)
	# Time stopped with the old crew still on its way off: show how things stand, not the change half made.
	var halfway := not moving and _clock - _set_at < COMING_S
	# The land under it comes in finer after a load or a long flight, and people set out on the coarse land would stand in it.
	var shifted := not arrived and _ground_moved()
	if not arrived and key == _shown and not moved and not halfway and not shifted:
		reading = next
		return
	var blow := int(next.condition) == Condition.STRUCK
	if not arrived and running and not blow and not shifted and _since < DWELL_S:
		return
	focus = gid
	_town = town
	reading = next
	_shown = key
	_since = 0.0
	set_scene(gid, layout, km, arrived or moved or shifted or not moving)


# What is drawn of a reading at a pace of so many years a second. Faster than a year a second a season's blow
# and its mending flash by, so only the standing states are shown: want, plenty, or the day's work.
static func shown_at(r: Dictionary, pace: float) -> Dictionary:
	if pace <= FASTEST:
		return r
	var out := r.duplicate()
	if int(r.condition) in [Condition.STRUCK, Condition.MENDING]:
		out.condition = Condition.LEAN if bool(r.short_of_food) else Condition.ORDINARY
		out.cause = Cause.HUNGER if bool(r.short_of_food) else Cause.NONE
		out.high_water = 0.0
	out.harvest = false
	return out


# Everything of a reading that changes the scene.
static func key_of(r: Dictionary) -> String:
	return "%d|%d|%s|%s|%s|%d" % [int(r.condition), int(r.cause), r.harvest, r.dry, r.hungry,
		ceili(float(r.high_water) * 4.0) if int(r.cause) == Cause.FLOOD else 0]


# A line for a viewer who asks what they are looking at (the place's tooltip). "" on an ordinary day.
static func words(r: Dictionary) -> String:
	var cause := int(r.cause)
	match int(r.condition):
		Condition.THRIVING:
			return "Thriving: well fed for years, with goods changing hands"
		Condition.LEAN:
			var why: String = {Cause.DROUGHT: "drought", Cause.FLOOD: "flooded fields", Cause.COLD: "cold", Cause.CROWDING: "more mouths than the land feeds"}.get(cause, "")
			var what := "Going hungry" if bool(r.hungry) else "Eating less, with lean months ahead"
			return what + (": " + why if why != "" else "")
		Condition.STRUCK:
			return {Cause.FLOOD: "Flooded: carrying what they can to higher ground", Cause.STORM: "A storm has just struck: clearing the wreckage",
				Cause.RAID: "Raided: gathered in the square, with a watch on the roads"}.get(cause, "")
		Condition.MENDING:
			return {Cause.FLOOD: "Mending after the flood: digging out the silt", Cause.STORM: "Mending after the storm: rebuilding homes",
				Cause.RAID: "Mending after the raid: rebuilding homes", Cause.HUNGER: "Recovering from hunger: filling the stores again"}.get(cause, "")
	return "Bringing in the harvest" if bool(r.harvest) else ""


# --- Setting a scene ------------------------------------------------------------------

func set_scene(gid: int, layout: Dictionary, km: float, at_once: bool) -> void:
	var t0 := Time.get_ticks_usec()
	_c = layout.site
	var f := RegionView.frame_at(_c)
	_up = f[0]
	_north = f[1]
	_east = f[2]
	_m = 1.0 / (km * 1000.0)
	_biome = int(layout.get("biome", 8))
	_routes = []
	_spans = {}
	_actors = PackedFloat32Array()
	_things = {}
	_level = -1e9
	_wet_ground = PackedVector2Array()
	_r0 = 1.0
	_r0 = 1.0 + _heights(PackedVector2Array([Vector2.ZERO]))[0] * _m
	_stood_on = _heights(LOOKED_AT)
	_net = _streets(layout)
	var s := _spots(gid, layout)
	var r := reading
	var flood := int(r.cause) == Cause.FLOOD and int(r.condition) in [Condition.STRUCK, Condition.MENDING]
	_lay_water(s, flood, int(r.condition) == Condition.STRUCK, float(r.high_water) if int(r.condition) == Condition.STRUCK else clampf(1.6 * float(r.strength), 0.35, 0.8))
	var n := clampi(roundi(8.0 + 1.5 * sqrt(float(layout.pop))), 12, MOST)
	match int(r.condition):
		Condition.THRIVING: _thriving(s, n)
		Condition.LEAN: _lean(s, n)
		Condition.STRUCK:
			match int(r.cause):
				Cause.FLOOD: _flooded(s, n)
				Cause.RAID: _raided(s, n)
				_: _storm_struck(s, n)
		Condition.MENDING: _mending(s, n)
		_: _ordinary(s, n)
	_lay_cart_ways(s, layout)
	_settle_routes()
	main.sim.set_street_folk(_c, _r0, _routes, _actors, _clock, at_once)
	_set_at = _clock - (COMING_S if at_once else 0.0)
	_put_down()
	_ground.visible = true
	_last = []
	set_ms = (Time.get_ticks_usec() - t0) / 1000.0


func _dir(at: Vector2) -> Vector3:
	return (_c + (_east * at.x + _north * at.y) * _m).normalized()


func _spot(dir: Vector3) -> Vector2:
	var v := dir - _c
	return Vector2(v.dot(_east), v.dot(_north)) / _m


# The ground's height at each spot as it is drawn, in metres over the site's own.
# Whether the land the scene was set on has changed since, looked at under the square and round it.
func _ground_moved() -> bool:
	var now := _heights(LOOKED_AT)
	for i in now.size():
		if absf(now[i] - _stood_on[i]) > 0.1:
			return true
	return false


func _heights(at: PackedVector2Array) -> PackedFloat64Array:
	var dirs := PackedVector3Array()
	for p in at:
		dirs.append(_dir(p))
	var known: Array = view._known()
	var radii: PackedFloat64Array = main.sim.land_samples(known[0], known[1], dirs, view._exaggeration())[2]
	for i in radii.size():
		radii[i] = (radii[i] - _r0) / _m
	return radii


# The town's own streets as a net to walk on, and the square as a fine grid round what stands there.
func _streets(layout: Dictionary) -> AStar2D:
	var net := AStar2D.new()
	_solid = (layout.get("standing", []) as Array).duplicate()   # a market adds its stalls
	var at := {}
	var span := int(SQUARE_M / SQUARE_STEP)
	for x in range(-span, span + 1):
		for y in range(-span, span + 1):
			var p := Vector2(x, y) * SQUARE_STEP
			if p.length() > SQUARE_M or _taken(p, 0.7):
				continue
			var id := net.get_available_point_id()
			net.add_point(id, p)
			at[Vector2i(x, y)] = id
			for d: Vector2i in [Vector2i(-1, 0), Vector2i(0, -1), Vector2i(-1, -1), Vector2i(-1, 1)]:
				if at.has(Vector2i(x, y) + d):
					net.connect_points(id, at[Vector2i(x, y) + d])
	for way: Array in _town.streets:
		var pts: PackedVector2Array = way[0]
		var last := -1
		for i in pts.size():
			var from := pts[i - 1] if i > 0 else pts[0]
			var steps := maxi(1, ceili(from.distance_to(pts[i]) / STREET_STEP)) if i > 0 else 1
			for k in range(1, steps + 1):
				var p := from.lerp(pts[i], float(k) / steps)
				var near := net.get_closest_point(p) if net.get_point_count() > 0 else -1
				var id := near
				if near < 0 or net.get_point_position(near).distance_to(p) > (3.0 if last >= 0 else 9.0):
					id = net.get_available_point_id()
					net.add_point(id, p)
				if last >= 0 and last != id:
					net.connect_points(last, id)
				last = id
	return net


func _taken(p: Vector2, room: float) -> bool:
	for s: Array in _solid:
		if p.distance_to(s[0]) < float(s[1]) + room:
			return true
	return false


# The real spots a scene is played between, nearest the square first.
func _spots(gid: int, layout: Dictionary) -> Dictionary:
	var doors: Array = []
	for i in mini(int(_town.lived), 90):
		var o := i * TownDresser.STRIDE
		var face: float = _town.homes[o + 2]
		doors.append([TownDresser._at(_town.homes, i, 0.0, -(TownDresser.PLOT_DEPTH * 0.5 + 0.6)), face, i])
	doors.sort_custom(func(a: Array, b: Array) -> bool: return (a[0] as Vector2).length_squared() < (b[0] as Vector2).length_squared())
	doors.resize(mini(doors.size(), 26))   # a town's crowd is played out round its heart, where the camera is
	var store := _spot(layout.storehouse_pos)
	var inward := -store.normalized() if store.length() > 1.0 else Vector2.RIGHT
	# Where its streets leave for the fields: the outermost points, one to a quarter of the compass.
	var ends: Array = []
	var ids := Array(_net.get_point_ids())
	ids.sort_custom(func(a: int, b: int) -> bool: return _net.get_point_position(a).length_squared() > _net.get_point_position(b).length_squared())
	for id: int in ids:
		var p := _net.get_point_position(id)
		if p.length() < 30.0 or ends.size() >= 5:
			break
		if p.length() < 64.0 and ends.all(func(e: Vector2) -> bool: return e.distance_to(p) > 45.0):
			ends.append(p)
	if ends.is_empty():
		ends = [Vector2.from_angle(TAU * _r(gid, 3)) * SQUARE_M]
	var gardens: Array = []
	var plots: PackedFloat32Array = _town.closes
	for i in plots.size() / TownDresser.STRIDE:
		var p := TownDresser._at(plots, i, 0.0, -4.0)
		if p.length() < 60.0 and gardens.size() < 14:
			gardens.append(p)
	# Water: down to the river where their first street reaches it, else the well.
	var water := {"at": _spot(layout.square_pos) * 2.0, "river": false}
	if int(_town.front) == 1:
		var l: Vector3 = _town.landing
		if l.z <= _town.age:
			water = {"at": Vector2(l.x, l.y), "river": true}
	return {"id": gid, "doors": doors, "store": store + inward * 6.5, "store_face": (-inward).angle(), "inward": inward,
		"ends": ends, "gardens": gardens, "water": water, "homes": layout.get("homes", [])}


func _r(k: int, salt: int) -> float:
	return PlacesView._hash(int(_town.seed) * 7 + k, salt)


# A clear spot in the square about so far from its middle.
func _open(k: int, salt: int, least := 6.0, most := 22.0) -> Vector2:
	for turn in 10:
		var p := Vector2.from_angle(TAU * _r(k * 13 + turn, salt)) * lerpf(least, most, _r(k * 17 + turn, salt + 1))
		if not _taken(p, 1.0):
			return p
	return Vector2.from_angle(TAU * _r(k, salt)) * SQUARE_M


# Sends someone on their round between two spots, by the streets. Keys of `as_`: out, out_load, back, back_load, end,
# end_load, end_s, home, home_load, home_s, face, home_face, speed, lane.
func _send(from: Vector2, to: Vector2, as_: Dictionary) -> void:
	var k := _actors.size() / 18
	var seed := _r(k, 901)
	var key := [from.snappedf(0.5), to.snappedf(0.5)]
	if not _spans.has(key):
		var way := PackedVector2Array([from])
		var a := _net.get_closest_point(from)
		var b := _net.get_closest_point(to)
		if a >= 0 and from.distance_to(to) > 4.0:
			way.append_array(_net.get_point_path(a, b))
		way.append(to)
		_spans[key] = _routes.size()
		_routes.append(way)
	var out: int = as_.get("out", P.WALK)
	var back: int = as_.get("back", out)
	var end: int = as_.get("end", P.IDLE)
	var pace: float = as_.get("speed", PACE.get(out, 1.5)) * lerpf(0.9, 1.12, _r(k, 907))
	_actors.append_array([_spans[key], 0.0, pace, lerpf(0.5, 1.5, _r(k, 911)) + float(as_.get("lane", 0.0)),
		out, as_.get("out_load", L.NONE), back, as_.get("back_load", L.NONE), end, as_.get("end_load", as_.get("out_load", L.NONE)),
		float(as_.get("end_s", 3.0)) * lerpf(0.8, 1.25, _r(k, 919)), as_.get("home", P.IDLE), as_.get("home_load", as_.get("back_load", L.NONE)),
		float(as_.get("home_s", 1.5)), as_.get("face", -100.0), as_.get("home_face", -100.0), seed, FOLK_SCALE * lerpf(0.92, 1.07, _r(k, 929))])
	_actors[_actors.size() - 17] = 400.0 * _r(k, 937)


# Someone who stays where they are.
func _stand(at: Vector2, pose: int, face: float, load := L.NONE) -> void:
	_send(at, at, {"out": pose, "end": pose, "end_load": load, "out_load": load, "end_s": 600.0, "home": pose, "home_load": load,
		"face": face, "home_face": face, "back_load": load})


# A knot of people talking, turned to each other.
func _talk(at: Vector2, n: int, pose := P.TALK) -> void:
	for i in n:
		var a := TAU * (i + 0.3 * _r(int(at.x) + i, 941)) / n
		_stand(at + Vector2.from_angle(a) * (0.75 + 0.14 * n), pose if i % 2 == 0 or pose != P.TALK else P.IDLE, a + PI)


func _put(key: String, at: Vector2, face: float, s := 1.0) -> void:
	if not _things.has(key):
		_things[key] = []
	(_things[key] as Array).append([at, face, s])


func _door(s: Dictionary, k: int) -> Array:
	return (s.doors as Array)[posmod(k, (s.doors as Array).size())] if not (s.doors as Array).is_empty() else [_open(k, 31), 0.0]


# --- The vocabulary -------------------------------------------------------------------

# The day's work: a few errands to the well and the store, hands in the gardens and out to the fields, neighbours
# talking. In the season that brings the crop in, the fields empty into the store.
func _ordinary(s: Dictionary, n: int) -> void:
	var talkers := maxi(2, roundi(n * 0.16))
	_talk(_open(1, 41), clampi(talkers, 2, 4))
	var reaping: bool = reading.harvest
	var hands := roundi(n * (0.62 if reaping else 0.24))
	for i in hands:
		var out: Vector2 = s.ends[i % (s.ends as Array).size()]
		var off := Vector2.from_angle(TAU * _r(i, 43)) * (2.0 + 5.0 * _r(i, 47))
		if reaping:
			_send(s.store + Vector2(-s.inward.y, s.inward.x) * (2.0 * (i % 3) - 2.0), out + off, {"out": P.WALK, "back": P.CARRY, "back_load": L.SHEAF,
				"end": P.HOE, "end_load": L.NONE, "end_s": 5.0, "home_s": 1.5})
		else:
			_send(_door(s, i * 2)[0], out + off, {"out_load": L.SHOULDERED, "back_load": L.SHOULDERED, "end": P.HOE, "end_load": L.TOOL, "end_s": 26.0})
	if reaping:
		for i in clampi(roundi(3.0 * float(reading.crop)), 1, 5):
			_put("farmyard/rick_round", s.store + s.inward.rotated(1.25 - 0.62 * i) * 7.0, 0.0, 0.62)
	var garden: Array = s.gardens
	for i in mini(garden.size(), roundi(n * 0.14)):
		_stand(garden[i], P.HOE, TAU * _r(i, 53), L.TOOL)
	_errands(s, n)


# Those with nothing out of the common to do: to the well or the river, and to the store.
func _errands(s: Dictionary, n: int) -> void:
	while _actors.size() / 18 < n:
		var i := _actors.size() / 18
		var door := _door(s, i)
		if i % 2 == 0:
			_send(door[0], s.water.at if s.water.river else _open(i, 59, 7.0, 12.0), {"out_load": L.EMPTY, "back": P.HOLD, "back_load": L.BASKET, "end_s": 4.0})
		else:
			_send(door[0], s.store + Vector2(-s.inward.y, s.inward.x) * (3.0 * _r(i, 61) - 1.5), {"back": P.CARRY, "back_load": L.SACK, "end_s": 3.0, "face": s.store_face})


# Plenty: a full market round the square, goods heaped by it, people buying, carrying and lingering.
func _thriving(s: Dictionary, n: int) -> void:
	var pitches := clampi(3 + n / 7, 4, 9)
	var fronts: Array = []
	for i in pitches * 3:
		if fronts.size() >= pitches:
			break
		var a := TAU * i / (pitches * 1.6) + TAU * _r(0, 67)
		var at := Vector2.from_angle(a) * (15.0 + 3.0 * (i % 2))
		if _taken(at, 2.4) or _in_street(at, 2.6):
			continue
		_solid.append([at, 1.9])
		_put(["stalls/awning", "stalls/booth", "stalls/awning"][i % 3], at, a + PI, 1.0)
		_put(["cargo/grain_local", "cargo/timber_local", "cargo/fish_local"][i % 3] if i % 3 != 2 or s.water.river else "cargo/grain_local", at + Vector2.from_angle(a + 1.2) * 3.2, a, 0.62)
		_stand(at + Vector2.from_angle(a + PI) * 1.6 + Vector2.from_angle(a + PI * 0.5) * 1.1, P.TALK, a + PI)
		fronts.append([at + Vector2.from_angle(a + PI) * 3.1, a])
		for k in 2:
			_stand(at + Vector2.from_angle(a + PI) * (2.9 + 0.5 * k) + Vector2.from_angle(a + PI * 0.5) * (1.5 * k - 0.9), P.TALK if (i + k) % 2 else P.IDLE, a, L.BASKET if (i + k) % 2 == 0 else L.NONE)
	if fronts.is_empty():
		fronts = [[_open(3, 71), 0.0]]
	_talk(_open(2, 73), 4)
	if n > 16:
		_talk(_open(5, 79), 5)
	for i in roundi(n * 0.16):
		var front: Array = fronts[i % fronts.size()]
		_send(s.store, front[0], {"out": P.CARRY, "out_load": L.SACK, "back": P.WALK, "end": P.TALK, "end_load": L.NONE, "end_s": 3.0, "speed": 1.7})
	while _actors.size() / 18 < mini(roundi(n * 1.35), MOST):
		var i := _actors.size() / 18
		var front: Array = fronts[(i * 5) % fronts.size()]
		var beside := Vector2.from_angle(float(front[1]) + PI * 0.5) * (1.5 * _r(i, 83) - 0.5)
		_send(_door(s, i)[0], front[0] + beside, {"back": P.HOLD if i % 3 else P.CARRY, "back_load": L.BASKET if i % 3 else L.SACK,
			"end": P.TALK, "end_load": L.NONE, "end_s": 24.0, "face": float(front[1])})


# Want: a line at the store with empty baskets, people sat down against their walls, nobody hurrying; and
# where the rain or the river has failed, water carried a long way.
func _lean(s: Dictionary, n: int) -> void:
	var side := Vector2(-s.inward.y, s.inward.x)
	var line := clampi(roundi(n * 0.42), 4, 18)
	var at: Vector2 = s.store
	var ahead: Vector2 = s.inward
	for i in line:
		_stand(at, P.SLUMP, (-ahead).angle() if i > 0 else float(s.store_face), L.EMPTY)
		# Back from the door and round the square, past what stands there.
		for turn in 12:
			var way := ahead.rotated(0.22 * ((turn + 1) / 2) * (1.0 if turn % 2 == 1 else -1.0))
			if turn == 0 and at.length() < 13.0 and i > 1:
				way = ahead.rotated(0.18)
			if not _taken(at + way * 1.7, 0.6):
				ahead = way
				break
		at += ahead * 1.7
	for i in 3:
		_put("cargo/empty_skids", s.store + side * (4.2 + 2.6 * i) - s.inward * 0.5, s.store_face, 0.72)
	for i in roundi(n * (0.34 if reading.hungry else 0.20)):
		var door := _door(s, i)
		var out := Vector2.from_angle(door[1])
		_stand(door[0] - out * 0.4 + Vector2(-out.y, out.x) * (2.4 * _r(i, 89) - 1.2), P.SIT, door[1])
	while _actors.size() / 18 < n:
		var i := _actors.size() / 18
		var door := _door(s, i * 3)
		if reading.dry:
			_send(door[0], s.water.at + Vector2.from_angle(TAU * _r(i, 97)) * 1.5, {"out": P.TRUDGE, "out_load": L.YOKE, "back": P.TRUDGE, "back_load": L.YOKE,
				"end": P.HUDDLE, "end_load": L.NONE, "end_s": 6.0})
		else:
			_send(door[0], s.store + side * (2.0 + _r(i, 101)), {"out": P.TRUDGE, "out_load": L.EMPTY, "back": P.TRUDGE, "back_load": L.EMPTY, "end": P.SLUMP, "end_s": 7.0})


# Floodwater in the low streets: out of the lowest homes with what they can carry, up to the highest ground their
# streets reach, and back for more; those already there wave the rest up.
func _flooded(s: Dictionary, n: int) -> void:
	var high := _refuge()
	var wet: Array = []
	var dry: Array = []
	var fronts := PackedVector2Array()
	for d: Array in s.doors:
		fronts.append(d[0])
	var z := _heights(fronts)
	for i in fronts.size():
		var deep := _level - z[i]
		if deep > 0.05 and deep < 1.3:
			wet.append(s.doors[i])
		elif deep <= 0.05:
			dry.append(s.doors[i])
	if wet.is_empty():
		wet = dry if not dry.is_empty() else [[_open(1, 103), 0.0]]
	var out := (high as Vector2).normalized()
	var camp := roundi(n * 0.30)
	for i in camp:
		var p: Vector2 = high
		for turn in 8:
			p = high + Vector2.from_angle(TAU * _r(i + 31 * turn, 107)) * (1.5 + 5.5 * sqrt(_r(i + 31 * turn, 109)))
			if not _taken(p, 0.7) and not _on_plot(p, 5.0) and not _in_close(p):
				break
		var toward: Vector2 = (wet[0][0] as Vector2) - p
		if i % 4 == 0:
			_stand(p, P.BECKON, toward.angle())
		else:
			_stand(p, P.HUDDLE if i % 4 == 1 else P.IDLE, toward.angle(), L.BUNDLE)
	for i in n - camp:
		var from: Array = wet[i % wet.size()]
		_send(from[0], high + Vector2.from_angle(TAU * _r(i, 113)) * (2.0 + 4.0 * _r(i, 127)) - out * 3.0,
			{"out": P.RUN, "out_load": L.BUNDLE, "back": P.RUN, "end": P.HUDDLE, "end_load": L.NONE, "end_s": 1.5, "home": P.HUDDLE, "home_s": 2.0,
			"speed": 3.2, "lane": 1.6 * (_r(i, 131) - 0.5)})


# After a storm that cost them something: timber and trunks across the ways, dragged clear by many hands.
func _storm_struck(s: Dictionary, n: int) -> void:
	var hurt := _wreck(s, 3 + roundi(5.0 * float(reading.strength)), 1.0)
	# A blow that cost a large place little has only some of them at it.
	var busy := roundi(n * (0.45 + 0.55 * float(reading.strength)))
	while _actors.size() / 18 < busy:
		var i := _actors.size() / 18
		var at: Array = hurt[0 if i % 2 == 0 else i % hurt.size()]
		if i % 5 == 0:
			_stand((at[0] as Vector2) + Vector2.from_angle(TAU * _r(i, 139)) * 2.2, P.BECKON, TAU * _r(i, 149))
		elif i % 5 == 1:
			_stand((at[0] as Vector2) + Vector2.from_angle(TAU * _r(i, 151)) * 2.6, P.SHOVEL, TAU * _r(i, 157), L.TOOL)
		else:
			_send(at[0] + Vector2.from_angle(TAU * _r(i, 163)) * 2.0, _open(i % 3, 167, 14.0, 20.0), {"out": P.CARRY, "out_load": L.PLANK, "back": P.RUN,
				"end": P.HUDDLE, "end_load": L.NONE, "end_s": 1.2, "home": P.HUDDLE, "home_s": 2.5, "speed": 1.9})
	_errands(s, n)


# After raiders: everyone drawn in to the square with what they have left, and a watch where the roads come in.
func _raided(s: Dictionary, n: int) -> void:
	for i in clampi(n / 4, 3, 10):
		var e: Vector2 = s.ends[i % (s.ends as Array).size()]
		_stand(e + Vector2(-e.y, e.x).normalized() * (3.2 * (i / (s.ends as Array).size()) - 1.6), P.IDLE, e.angle(), L.STAFF)
	var heart := _open(6, 173, 7.0, 13.0)
	var crowd := roundi(n * 0.45)
	for i in crowd:
		var p := heart + Vector2.from_angle(TAU * _r(i, 179)) * (1.0 + 4.0 * sqrt(_r(i, 181)))
		_stand(p, [P.HUDDLE, P.SLUMP, P.SIT][i % 3], (heart - p).angle(), L.BUNDLE if i % 3 == 1 else L.NONE)
	while _actors.size() / 18 < n:
		var i := _actors.size() / 18
		_send(_door(s, i)[0], heart + Vector2.from_angle(TAU * _r(i, 191)) * 5.0, {"out": P.RUN, "out_load": L.BUNDLE, "back": P.RUN, "end": P.HUDDLE,
			"end_load": L.NONE, "end_s": 3.0, "speed": 3.0})


# The blow is past: silt dug out of the low homes, homes put back up, or the stores filled again.
func _mending(s: Dictionary, n: int) -> void:
	var cause := int(reading.cause)
	if cause == Cause.HUNGER:
		_talk(_open(7, 193), 3)
		for i in 3:
			_put("cargo/grain_local" if i < 2 else "cargo/empty_skids", s.store + Vector2(-s.inward.y, s.inward.x) * (4.4 + 2.8 * i), s.store_face, 0.7)
		for i in roundi(n * 0.22):
			var g: Array = s.gardens
			_stand(g[i % g.size()] + Vector2.from_angle(TAU * _r(i, 197)) * 2.0 if not g.is_empty() else s.ends[i % (s.ends as Array).size()] + Vector2(2 * i, 0), P.HOE, TAU * _r(i, 199), L.TOOL)
		while _actors.size() / 18 < n:
			var i := _actors.size() / 18
			if i % 5 < 3:
				_send(s.ends[i % (s.ends as Array).size()], s.store + Vector2(-s.inward.y, s.inward.x) * (3.0 * _r(i, 211) - 1.5), {"out": P.CARRY, "out_load": L.SACK,
					"back": P.WALK, "end": P.HUDDLE, "end_load": L.NONE, "end_s": 2.0})
			else:
				_send(_door(s, i)[0], s.store, {"out_load": L.EMPTY, "back": P.HOLD, "back_load": L.BASKET, "end_s": 3.0, "face": s.store_face})
		return
	if cause == Cause.FLOOD:
		var low: Array = []
		var fronts := PackedVector2Array()
		for d: Array in s.doors:
			fronts.append(d[0])
		var z := _heights(fronts)
		for i in fronts.size():
			if z[i] < _level + 0.3:
				low.append(s.doors[i])
		if low.is_empty():
			low = (s.doors as Array).slice(0, 4) if not (s.doors as Array).is_empty() else [[_open(1, 223), 0.0]]
		while _actors.size() / 18 < n:
			var i := _actors.size() / 18
			var at: Vector2 = low[i % low.size()][0]
			if i % 5 < 3:
				# Between the homes, and at their doors.
				var spot := _wet_ground[int(_r(i, 228) * _wet_ground.size())] if not _wet_ground.is_empty() and i % 5 < 2 else at
				_stand(spot + Vector2.from_angle(TAU * _r(i, 227)) * (1.0 + 2.6 * _r(i, 229)), P.SHOVEL, TAU * _r(i, 233), L.TOOL)
			else:
				_send(at, s.water.at if s.water.river else s.ends[i % (s.ends as Array).size()], {"out": P.HOLD, "out_load": L.BASKET, "back": P.WALK, "back_load": L.EMPTY, "end_s": 1.5})
		return
	# Storm or raid.
	var hurt := _wreck(s, 3 + roundi(4.0 * float(reading.strength)), 0.4)
	for i in hurt.size():
		var out := Vector2.from_angle(hurt[i][1])
		_put("farmyard/woodpile", (hurt[i][0] as Vector2) + Vector2(-out.y, out.x) * 4.4, hurt[i][1], 0.9)
	while _actors.size() / 18 < n:
		var i := _actors.size() / 18
		var h: Array = hurt[i % hurt.size()]
		var out := Vector2.from_angle(h[1])
		if i % 5 < 2:
			_stand((h[0] as Vector2) - out * 0.3 + Vector2(-out.y, out.x) * (3.4 * _r(i, 239) - 1.7), P.HAMMER, float(h[1]) + PI, L.MALLET)
		elif i % 5 < 4:
			_send(s.store, (h[0] as Vector2) + out * 1.5, {"out": P.CARRY, "out_load": L.PLANK, "back": P.WALK, "end": P.HUDDLE, "end_load": L.NONE, "end_s": 2.0})
		else:
			_send(_door(s, i)[0], s.store, {"back": P.CARRY, "back_load": L.SACK, "end_s": 3.0, "face": s.store_face})


# Homes the wind tore at, with what came down lying in front of them. After a storm they are the ones drawn with
# their roofs open (TownDresser.hurt); after a raid which homes isn't recorded, so they
# are drawn by lot from the place's own seed.
func _wreck(s: Dictionary, homes: int, amount: float) -> Array:
	var hurt: Array = []
	if amount > 0.5:   # and what blew into the square, where everyone sets to
		var heap := _open(9, 283, 8.0, 15.0)
		hurt.append([heap, (-heap).angle()])
		for i in 5:
			var at := heap + Vector2.from_angle(TAU * _r(i, 293)) * (0.8 + 0.7 * i)
			if not _taken(at, 1.6):
				_put(["deadwood/trunk", "cargo/timber_local", "deadwood/driftwood"][i % 3], at, TAU * _r(i, 307), 0.85)
	var open := (s.doors as Array).filter(func(d: Array) -> bool: return int(_town.hurt.get(d[2], 2)) < 2)   # not those closed again
	if int(reading.cause) != Cause.STORM:
		open.clear()
	for i in homes:
		var d: Array = open[i] if i < open.size() else _door(s, int(_r(i, 251) * (s.doors as Array).size()))
		if hurt.has(d) or i >= open.size() and not open.is_empty():
			continue
		hurt.append(d)
		var at: Vector2 = d[0]
		_put("deadwood/trunk", at + Vector2.from_angle(TAU * _r(i, 257)) * 2.5, TAU * _r(i, 263), 0.95)
		if amount > 0.5:
			_put("deadwood/driftwood", at + Vector2.from_angle(TAU * _r(i, 269)) * 3.5, TAU * _r(i, 271), 0.9)
			_put("cargo/timber_local", at + Vector2.from_angle(TAU * _r(i, 277)) * 3.0, TAU * _r(i, 281), 0.7)
	return hurt


func _on_plot(p: Vector2, room: float) -> bool:
	for i in int(_town.lived):
		if p.distance_to(Vector2(_town.homes[i * TownDresser.STRIDE], _town.homes[i * TownDresser.STRIDE + 1])) < room:
			return true
	return false


# Inside the fence of a garden or a paddock.
func _in_close(p: Vector2) -> bool:
	for i in (_town.closes as PackedFloat32Array).size() / TownDresser.STRIDE:
		var o := i * TownDresser.STRIDE
		var from := (p - Vector2(_town.closes[o], _town.closes[o + 1])).rotated(-_town.closes[o + 2])
		if absf(from.x) < 6.6 and absf(from.y) < 6.6:
			return true
	return false


func _in_street(p: Vector2, room: float) -> bool:
	for way: Array in _town.streets:
		var pts: PackedVector2Array = way[0]
		for i in pts.size() - 1:
			if Geometry2D.get_closest_point_to_segment(p, pts[i], pts[i + 1]).distance_to(p) < room:
				return true
	return false


# The highest dry ground their streets reach without going far.
func _refuge() -> Vector2:
	var ids := _net.get_point_ids()
	var at := PackedVector2Array()
	for id in ids:
		at.append(_net.get_point_position(id))
	var z := _heights(at)
	var best := Vector2.ZERO
	var most := -1e9
	for i in at.size():
		if at[i].length() > 110.0 or _taken(at[i], 4.0):
			continue
		var worth := minf(z[i] - _level, 6.0) - 0.02 * at[i].length()
		if worth > most:
			most = worth
			best = at[i]
	# Nobody runs through water over their heads.
	for i in at.size():
		var deep := _level - z[i]
		_net.set_point_weight_scale(ids[i], 1.0 + 5.0 * maxf(deep, 0.0))
		if deep > 1.3:
			_net.set_point_disabled(ids[i], true)
	return best


# --- Water, props and routes on the land -----------------------------------------------

# The water a flood leaves standing in the low part of the place. The simulation knows how far the river stands
# over the ground they live on, not which homes are wet: the level takes a share of the homes that grows with it,
# lowest first, and the sheet fills the drawn land up to that level from the river's side.
func _lay_water(s: Dictionary, flood: bool, standing: bool, high: float) -> void:
	_water.visible = false
	_silt.visible = false
	if not flood or (s.doors as Array).is_empty():
		return
	var fronts := PackedVector2Array()
	for d: Array in s.doors:
		fronts.append(d[0])
	var z := Array(_heights(fronts))
	z.sort()
	_level = minf(z[int((z.size() - 1) * lerpf(0.18, 0.55, high))] + 0.35, float(z[0]) + 1.7)
	var wide := 0.0
	for p in fronts:
		wide = maxf(wide, p.length())
	var half := ceili((clampf(wide, 40.0, 130.0) + 40.0) / WATER_CELL)
	var row := 2 * half + 1
	var at := PackedVector2Array()
	for y in row:
		for x in row:
			at.append(Vector2(x - half, y - half) * WATER_CELL)
	var ground := _heights(at)
	# From the lowest wet corner on the river's side, over everything below the level it touches.
	var to_water: Vector2 = _town.to_water
	if s.water.river:
		to_water = (s.water.at as Vector2).normalized()
	var first := -1
	var least := 1e9
	for i in at.size():
		var worth := ground[i] - 0.05 * at[i].dot(to_water)
		if ground[i] < _level and worth < least:
			least = worth
			first = i
	if first < 0:
		return
	var wet := PackedByteArray()
	wet.resize(at.size())
	wet[first] = 1
	var edge := [first]
	while not edge.is_empty():
		var i: int = edge.pop_back()
		var x := i % row
		var y := i / row
		for d: Vector2i in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
			if x + d.x < 0 or y + d.y < 0 or x + d.x >= row or y + d.y >= row:
				continue
			var j := i + d.x + d.y * row
			if wet[j] == 0 and ground[j] < _level:
				wet[j] = 1
				edge.append(j)
	for i in at.size():
		if wet[i] == 1 and _level - ground[i] > 0.1 and at[i].length() < 55.0 and not _on_plot(at[i], 8.0) and not _taken(at[i], 1.0):
			_wet_ground.append(at[i])
	var near := Array(_wet_ground)
	near.sort_custom(func(a: Vector2, b: Vector2) -> bool: return a.length_squared() < b.length_squared())
	_wet_ground = PackedVector2Array(near.slice(0, 12))
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var limit := half * WATER_CELL
	for y in row - 1:
		for x in row - 1:
			var c := [y * row + x, y * row + x + 1, (y + 1) * row + x + 1, (y + 1) * row + x]
			if wet[c[0]] + wet[c[1]] + wet[c[2]] + wet[c[3]] == 0:
				continue
			for k: int in [0, 2, 1, 0, 3, 2]:   # its face up
				var i: int = c[k]
				# Thins out toward the sheet's own rim, so it has no straight edge out in the country.
				var rim := clampf((limit - at[i].length()) / 25.0, 0.0, 1.0)
				st.set_normal(_up)
				st.set_uv(at[i])
				# Below nothing as well: the shore then runs smoothly between two corners of the net.
				st.set_color(Color(clampf(0.5 + (minf(_level - ground[i], 1.9) - 2.0 * (1.0 - rim)) * 0.25, 0.0, 1.0), 0, 0))
				st.add_vertex(_place(at[i], _level if standing else ground[i] + 0.10))
	var node := _water if standing else _silt
	node.mesh = st.commit()
	node.visible = true


func _place(at: Vector2, z: float) -> Vector3:
	return (_east * at.x + _north * at.y + _up * z) * _m


func _settle_routes() -> void:
	var all := PackedVector2Array()
	for way: PackedVector2Array in _routes:
		all.append_array(way)
	var z := _heights(all)
	var k := 0
	for i in _routes.size():
		var out := PackedVector3Array()
		for p: Vector2 in _routes[i]:
			out.append(Vector3(p.x, p.y, z[k]))
			k += 1
		_routes[i] = out


# From the store to the yards at work, or to the nearest doors where there are none: the ends the plain carts have.
func _lay_cart_ways(s: Dictionary, layout: Dictionary) -> void:
	cart_ways = []
	var ends := PackedVector2Array()
	for dir: Vector3 in layout.get("workshops", []):
		ends.append(_spot(dir))
	if ends.is_empty():
		for d: Array in (s.doors as Array).slice(0, 3):
			ends.append(d[0])
	for end in ends:
		var a := _net.get_closest_point(s.store)
		var b := _net.get_closest_point(end)
		var way := _net.get_point_path(a, b) if a >= 0 and a != b else PackedVector2Array()
		if way.size() < 2:
			continue
		var z := _heights(way)
		var at := PackedVector3Array()
		for i in way.size():
			at.append(_dir(way[i]) * (_r0 + z[i] * _m))
		cart_ways.append(at)


func _put_down() -> void:
	for key: String in _props:
		if not _things.has(key):
			(_props[key] as MultiMeshInstance3D).visible = false
	for key: String in _things:
		if not _props.has(key):
			var node := MultiMeshInstance3D.new()
			node.name = key.replace("/", "_")
			node.multimesh = MultiMesh.new()
			node.multimesh.transform_format = MultiMesh.TRANSFORM_3D
			node.multimesh.use_custom_data = true
			node.multimesh.mesh = SceneryAssets.mesh(key + "/LOD0")
			node.material_override = SceneryAssets.material(main, 3)
			_ground.add_child(node)
			_props[key] = node
		var mm: MultiMesh = (_props[key] as MultiMeshInstance3D).multimesh
		var list: Array = _things[key]
		var at := PackedVector2Array()
		for e: Array in list:
			at.append(e[0])
		var z := _heights(at)
		mm.instance_count = 0 if mm.mesh == null else list.size()
		(_props[key] as MultiMeshInstance3D).visible = mm.instance_count > 0
		for i in mm.instance_count:
			var face: float = list[i][1]
			var ahead := _east * cos(face) + _north * sin(face)
			var s: float = float(list[i][2]) * _m
			mm.set_instance_transform(i, Transform3D(Basis(ahead.cross(_up) * s, _up * s, -ahead * s), _place(at[i], z[i])))
			mm.set_instance_custom_data(i, Color(-1, _biome, _r(i, 307), 0))
