# The legendary beasts near the camera, and what they leave behind them (docs/legendary-beasts.md). The core
# says which animals there are and roughly where (SimCore.beasts_near); this finds a spot that suits each
# within a few kilometres, keeps it on the ground or in the sea there, and gives it something to do. Nothing
# here is read back by the simulation: an animal not drawn lives on all the same. Its call carries farther
# than a player can make out its shape.
class_name BeastView
extends Node3D

const LOOK_KM := 45.0           # how far from the place looked at animals are asked for
const SEEN_KM := 24.0           # the eye higher or farther than this makes out neither them nor their traces
const HEARD_KM := 10.0
const REFRESH_MS := 400
const HELD_KM := 16.0           # an animal already found is not moved while the camera is this near
const MOST := [2, 3, 4]         # animals drawn at once, by graphics preset
const CAVE_SCALE := 4.0
const SNOW_SPILLS := 22         # places round an ornadon's rim that snow pours from
const SNOW_FLAKES := 260        # to each
const KRILL_THREADS := 18        # winding in to a beyunga's mouth
const KRILL := 400               # to each
const CLEAR_KM := 0.046 * CAVE_SCALE         # no trees this near a cave's yard
const FASTEST := 1.6 / 52.0     # years a second: past this a season goes by too fast for an animal to be seen
const ORDER := ["furrowback", "trenchweaver", "floewinder", "veilwing", "mirewallow", "ornadon", "gloamstrider", "beyunga"]
# unit: metres to one unit of its model. loop: radius (m) of its round. pace: metres a second. stride: metres.
# track: half width and length of its trail (m). body: half width and length where the water meets it, and how
# far ahead of the middle that lies. deep: metres of sea it needs.
const KINDS := {
	"furrowback": {"unit": 136.0 / 2.04, "loop": 760.0, "pace": 2.6, "stride": 52.0, "track": Vector2(60.0, 2400.0)},
	"trenchweaver": {"unit": 184.0 / 3.30, "loop": 160.0, "pace": 0.4, "stride": 80.0, "sea": true, "deep": 160.0, "body": Vector3(9.6, 28.0, 20.0), "murk": 0.085},
	"floewinder": {"unit": 112.0 / 2.72, "loop": 150.0, "pace": 2.4, "stride": 52.0, "sea": true, "deep": 65.0, "body": Vector3(8.6, 38.0, -6.0), "murk": 0.11},
	"veilwing": {"unit": 28.0 / 2.10, "loop": 240.0, "pace": 8.0, "stride": 104.0},
	"mirewallow": {"unit": 52.0 / 2.10, "loop": 70.0, "pace": 0.55, "stride": 14.4, "track": Vector2(18.4, 200.0)},
	"ornadon": {"unit": 48.0 / 2.72, "loop": 240.0, "pace": 0.7, "stride": 16.0, "track": Vector2(15.0, 800.0)},
	"gloamstrider": {"unit": 22.0 / 2.40, "loop": 40.0, "pace": 0.55, "stride": 7.6},
	"beyunga": {"unit": 232.0 / 2.182, "loop": 420.0, "pace": 1.1, "stride": 184.0, "sea": true, "deep": 120.0, "body": Vector3(24.0, 82.0, 30.0), "murk": 0.022,
		"absorb": Vector3(0.115, 0.022, 0.017), "gleam": 1.8, "krill": true, "wake": 0.4},
}
# Where each limb is rooted, in the model's units (assets/art/src/legendary_beasts.py), the right one of each pair.
const HIPS := {
	"furrowback": [Vector3(0.14, 0.50, 0.15), Vector3(0.14, 0.22, 0.15), Vector3(0.12, -0.07, 0.15), Vector3(0.09, -0.35, 0.15)],
	"floewinder": [Vector3(0.15, 0.50, 0.05), Vector3(0.12, -0.27, 0.035), Vector3(0.004, -1.37, 0.108)],
	"mirewallow": [Vector3(0.23, 0.33, 0.12), Vector3(0.17, -0.30, 0.11)],
	"ornadon": [Vector3(0.27, 0.39, 0.58), Vector3(0.27, -0.52, 0.58)],
	"gloamstrider": [Vector3(0.26, 0.43, 0.63), Vector3(0.29, 0.26, 0.58), Vector3(0.30, 0.07, 0.56), Vector3(0.29, -0.11, 0.55), Vector3(0.27, -0.26, 0.52), Vector3(0.256, 0.67, 0.521)],
	"beyunga": [Vector3(0.17, 0.29, -0.12), Vector3(0.08, -0.39, -0.055)],
}
const ACROSS := 6               # quads across a trail
const STEP_M := 14.0            # and along it

var main: Node
var staged := false             # what stands here is set by a script (beast_shots.gd), not asked of the core
var clear_serial := 0            # counts up when the ground kept free of trees changes (scenery_view.gd)
var _bare := []                 # that ground: a direction for each
var _animals := {}              # id -> Dictionary
var _traces := {}               # key -> Dictionary
var _next_ms := 0
var _at := Vector3.ZERO
var _km := 6371.0
var _metre := 1.0
var _clock := 0.0
var _meshes := {}               # name -> Mesh; null while it loads
var _square: ArrayMesh


func setup(main_node: Node) -> void:
	main = main_node
	name = "BeastView"


func reset() -> void:
	for a in _animals.values() + _traces.values():
		a.node.queue_free()
	_animals.clear()
	_traces.clear()
	_next_ms = 0
	_keep_clear()


# Called each frame after the air (main.gd).
func update(sun: Vector3) -> void:
	var state: Dictionary = main.state
	_km = float(state.get("params", {}).get("radius_km", 6371.0))
	_metre = 1.0 / (_km * 1000.0)
	var delta := clampf(main.flow_time - _clock, 0.0, 0.1)
	_clock = main.flow_time
	var seen: bool = state.get("locked", false) and main.globe.overlay == 0 and main.rig.dist * _km < SEEN_KM and not main.journey.playing
	visible = seen
	if not seen:
		if main.rig.dist * _km > SEEN_KM * 3.0 and not (_animals.is_empty() and _traces.is_empty()):
			reset()
		return
	var target: Vector3 = main.rig.target
	var now := Time.get_ticks_msec()
	if not staged and (now >= _next_ms or _at.distance_to(target) * _km > 4.0):
		_next_ms = now + REFRESH_MS
		_at = target
		_gather(target)
	if _animals.is_empty() and _traces.is_empty():
		return
	var paused: bool = state.get("paused", false)
	var slow: bool = paused or main.speed_years_per_second() <= FASTEST
	var frame := get_process_delta_time()
	for a: Dictionary in _animals.values():
		_live(a, delta, frame, slow, sun)
	for t: Dictionary in _traces.values():
		_keep(t, frame, slow, sun)


# Soundscape listens from the eye, in planet radii. Only the nearest animal gets the air at a time.
func call_near() -> Dictionary:
	if not visible or _animals.is_empty() or main.rig.flying():
		return {}
	# The camera and body share the floating origin. rig.eye() adds the planet origin back.
	var eye: Vector3 = main.rig.camera.global_position
	var nearest := HEARD_KM
	var caller := {}
	for a: Dictionary in _animals.values():
		if a.show < 1.0 or not a.node.visible or a.sink > a.k.unit * 0.25:
			continue
		var km := eye.distance_to(a.body.global_position) * _km
		if km < nearest:
			nearest = km
			caller = a
	if caller.is_empty():
		return {}
	var gain := (1.0 - smoothstep(5.0, HEARD_KM, nearest)) / (1.0 + 0.45 * nearest)
	return {"id": caller.body.get_instance_id(), "kind": caller.kind, "gain": gain,
		"pitch": clampf(pow(caller.size, -0.25), 0.86, 1.32)}


# --- What there is ------------------------------------------------------------------------------------

func _gather(target: Vector3) -> void:
	var found := {}
	var rows: Array = main.sim.beasts_near(target, LOOK_KM)
	rows.sort_custom(func(a, b): return target.distance_squared_to(a.at) < target.distance_squared_to(b.at))
	for row: Dictionary in rows.slice(0, MOST[GraphicsQuality.level()]):
		found[row.id] = row
	for id in _animals.keys():
		var a: Dictionary = _animals[id]
		var held: bool = a.show > 0.05 and target.distance_to(a.dir) * _km < HELD_KM
		if held:
			found.erase(id)      # it stays where it was found, though the season has moved it on
		elif not found.has(id) or (found[id].at as Vector3).distance_to(a.asked) * _km > 0.5:
			a.node.queue_free()
			_animals.erase(id)
		else:
			found.erase(id)
	for id in found:
		var a := _settle(found[id])
		if not a.is_empty():
			_animals[id] = a
	_keep_clear()
	var marks := {}
	for row: Dictionary in main.sim.beast_traces_near(target, LOOK_KM):
		if row.what == "trace" and _shown_here(row):
			continue
		marks[row.key] = row
	for key in _traces.keys():
		if not marks.has(key) and target.distance_to(_traces[key].dir) * _km > HELD_KM:
			_traces[key].node.queue_free()
			_traces.erase(key)
		marks.erase(key)
	for key in marks:
		var t := _trace(marks[key])
		if not t.is_empty():
			_traces[key] = t


# Keep the cave and the paths the heavy animals tread free of trees. Clear the whole round
# when the animal settles so the trees don't pop in and out as it walks.
func _keep_clear() -> void:
	var bare := []
	var radii := PackedFloat64Array()
	for a: Dictionary in _animals.values():
		if a.has("yard"):
			bare.append(((a.dir as Vector3) + ((a.east as Vector3) * a.yard.x + (a.north as Vector3) * a.yard.y) * 0.7 * _metre).normalized())
			radii.append(CLEAR_KM)
		elif a.k.has("track"):
			var reach := maxf(26.0, 1.3 * a.k.track.x * a.size)
			var steps := ceili(TAU * a.k.loop / reach)
			for i in steps:
				var at := _path(a, TAU * a.k.loop * i / steps)
				bare.append(((a.dir as Vector3) + (a.east * at.x + a.north * at.y) * _metre).normalized())
				radii.append(reach / 1000.0)
	if bare == _bare:
		return
	_bare = bare
	main.sim.keep_clear(PackedVector3Array(bare), radii)
	clear_serial += 1


func _shown_here(row: Dictionary) -> bool:
	for a: Dictionary in _animals.values():
		if a.kind == row.kind and (a.asked as Vector3).distance_to(row.at) * _km < 6.0:
			return true
	return false


# --- Where it stands ----------------------------------------------------------------------------------

# Heights over the anchor (metres, as drawn) at places given in metres east and north of it.
func _heights(anchor: Dictionary, places: PackedVector2Array) -> PackedFloat32Array:
	var dirs := PackedVector3Array()
	dirs.resize(places.size())
	for i in places.size():
		dirs[i] = anchor.dir + (anchor.east * places[i].x + anchor.north * places[i].y) * _metre
	var rv: RegionView = main.region_view
	var r: PackedFloat64Array = main.sim.land_samples(rv.center, rv.radius_km, dirs, main.globe.exaggeration_now)[2]
	var out := PackedFloat32Array()
	out.resize(places.size())
	for i in places.size():
		out[i] = (r[i] - anchor.radius) / _metre - places[i].length_squared() * 0.5 * _metre
	return out


func _anchor(dir: Vector3) -> Dictionary:
	var f := RegionView.frame_at(dir)
	var rv: RegionView = main.region_view
	var r: PackedFloat64Array = main.sim.land_samples(rv.center, rv.radius_km, PackedVector3Array([f[0]]), main.globe.exaggeration_now)[2]
	return {"dir": f[0], "north": f[1], "east": f[2], "radius": r[0]}


# The best spot within a few kilometres of where the core puts it: level ground, or water deep enough. For
# bones ("bones"), dry level ground whatever the animal's own country was.
func _spot(at: Vector3, kind: String, rng: RandomNumberGenerator) -> Vector3:
	var k: Dictionary = KINDS.get(kind, {})
	var ashore := kind == "bones"
	var f := RegionView.frame_at(at)
	var best := at
	var best_score := -1e9
	var sea: bool = k.has("sea")
	for i in 48:
		var out := (18000.0 if sea or ashore else 2600.0) * pow(float(i) / 47.0, 1.5 if sea or ashore else 0.7)
		var a := i * 2.39996 + rng.randf() * 0.4
		var dir: Vector3 = (at + ((f[2] as Vector3) * cos(a) + (f[1] as Vector3) * sin(a)) * out * _metre).normalized()
		var score := 0.0
		if not sea:
			var river: Array = main.sim.river_nearest(dir)      # [km, the way off it, its middle, half its width, ..]
			if kind == "mirewallow" and river[0] < 6.0:
				dir = ((river[2] as Vector3) + (river[1] as Vector3) * maxf(float(river[3]) - 0.011, 0.6 * float(river[3])) / _km).normalized()   # at the water's edge
				score += 6.0
			elif float(river[0]) < float(river[3]) + 0.15:
				score -= 20.0
		var high: float = main.sim.ground_height_m(dir)
		if sea:
			score = minf(-high, k.deep) / k.deep * 10.0 - out / 9000.0
		else:
			if high < 1.0:
				score -= 50.0
			var water: Dictionary = main.sim.water_at(dir)
			if float(water.get("lake_m", -1e9)) > high + (1.5 if kind == "mirewallow" else -0.5):
				score -= 30.0
			var reach := 60.0 * CAVE_SCALE if kind == "gloamstrider" else 170.0
			var h := PackedFloat64Array()
			for j in 6:
				h.append(main.sim.ground_height_m((dir + ((f[2] as Vector3) * cos(j * TAU / 6.0) + (f[1] as Vector3) * sin(j * TAU / 6.0)) * reach * _metre).normalized()))
			var steep := 0.0
			for j in 3:
				steep = maxf(steep, absf(h[j] - h[j + 3]) / (2.0 * reach) * RegionView.EXAGGERATION)
			if kind == "mirewallow":        # where the trees stand back from the water
				score += 5.0 * smoothstep(0.62, 0.80, _glade(dir))
			if kind == "gloamstrider":      # an outcrop on a slope, in the open
				score += 8.0 * smoothstep(0.70, 0.84, _glade(dir)) - absf(steep - 0.22) * 20.0
			else:
				score -= steep * (6.0 if kind == "veilwing" else 25.0)
			if kind == "veilwing":           # over the thick of the wood
				score -= 8.0 * smoothstep(0.55, 0.80, _glade(dir))
			score -= out / 2600.0
		if score > best_score:
			best_score = score
			best = dir
	return best


# How open the wood is here, 0..1: the field the trees are planted by (SceneryView, its fine tiles).
func _glade(dir: Vector3) -> float:
	var uv := Globe._cube_face_uv(dir)
	return SceneryView._vnoise(uv[1] * _km * PI * 0.25, uv[2] * _km * PI * 0.25, 0.45, 107)


func _settle(row: Dictionary) -> Dictionary:
	var kind: String = row.kind
	var mesh := _mesh(kind)
	if mesh == null or (kind == "gloamstrider" and _mesh("cave_mouth") == null):
		return {}
	var k: Dictionary = KINDS[kind]
	var rng := RandomNumberGenerator.new()
	rng.seed = hash(row.id)
	var a := _anchor(_spot(row.at, kind, rng))
	a.merge({"kind": kind, "k": k, "asked": row.at, "size": float(row.size), "show": 0.0, "own": rng.randf() * 600.0,
		"walked": rng.randf() * TAU * k.loop, "gait": rng.randf(), "effort": 0.0, "act": 0.0, "sink": 0.0, "lift": 0.0, "lift_to": 0.0, "tilt": Vector3.UP, "tilt_to": Vector3.UP, "stamp": -1, "at": Vector2.ZERO, "heading": Vector2.UP, "metre": _metre, "sea": k.has("sea")})
	var node := _place(a)
	var body := MeshInstance3D.new()
	body.mesh = mesh
	body.custom_aabb = mesh.get_aabb().grow(mesh.get_aabb().size.length() * 0.35)
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/legends/%s.gdshader" % ("beast_sea" if a.sea else "beast"))
	_give(mat, {"kind": ORDER.find(kind), "unit": k.unit, "own": a.own, "noise_tex": main.globe.terrain_noise(), "hips": _hips(kind)})
	if a.sea:
		mat.render_priority = -24      # over the sea and its own mark on it, under the air (air_view.gd, -20)
		_give(mat, {"murk": k.murk})
		if k.has("absorb"):
			_give(mat, {"absorb": k.absorb, "gleam": k.gleam})
	body.material_override = mat
	body.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF if a.sea else GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	node.add_child(body)
	a.merge({"node": node, "body": body, "mat": mat, "marks": []})
	if kind == "ornadon":
		_shed_snow(a, rng)
	if k.has("krill"):
		_swarm(a, rng)
	if a.sea:
		_sea_marks(a, rng)
	elif kind == "gloamstrider":
		_cave(a, rng)
	elif kind == "mirewallow":
		_bank(a)
		_pools(a, rng)
	return a


# Snow sliding off the ornadon's dome, which is what shows how big it is. The flakes ride with the body and are
# moved by their shader (snow_fall.gdshader). The dome's rim is that of assets/art/src/legendary_beasts.py.
func _shed_snow(a: Dictionary, rng: RandomNumberGenerator) -> void:
	if Game.settings.reduce_motion:
		return
	var verts := PackedVector3Array()
	var colors := PackedColorArray()
	var corners := PackedVector2Array()
	var ways := PackedVector2Array()
	var order := PackedInt32Array()
	var unit: float = a.k.unit
	for spill in SNOW_SPILLS:
		# Round both flanks and the back, clear of the head.
		var turn := lerpf(0.55, TAU - 0.55, (spill + rng.randf_range(0.2, 0.8)) / SNOW_SPILLS)
		var moment := rng.randf()
		var period := rng.randf()
		for i in SNOW_FLAKES:
			var at := turn + rng.randf_range(-0.035, 0.035)
			var lift := 0.075 * pow(maxf(cos(at), 0.0), 2.0)
			var from := Vector3(0.66 * sin(at), 0.555 + lift, -(-0.14 + 0.86 * cos(at))) * unit
			var out := Vector2(sin(at) / 0.66, -cos(at) / 0.86).normalized()
			var colour := Color(moment, period, rng.randf(), rng.randf())
			var base := verts.size()
			for corner: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1)]:
				verts.append(from)
				colors.append(colour)
				corners.append(corner)
				ways.append(out)
			order.append_array([base, base + 1, base + 2, base, base + 2, base + 3])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = colors
	arrays[Mesh.ARRAY_TEX_UV] = corners
	arrays[Mesh.ARRAY_TEX_UV2] = ways
	arrays[Mesh.ARRAY_INDEX] = order
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var flakes := MeshInstance3D.new()
	flakes.mesh = mesh
	flakes.custom_aabb = (a.body as MeshInstance3D).mesh.get_aabb().grow(16.0)
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/legends/snow_fall.gdshader")
	_give(mat, {"own": a.own})
	flakes.material_override = mat
	flakes.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	(a.body as MeshInstance3D).add_child(flakes)
	a.snow = mat


# An empty node at the anchor, in metres: x east, y up, -z north.
# The shrimp a beyunga strains from the water, without which nobody would see that it feeds. The threads ride
# with the body and are moved by their shader (krill.gdshader).
func _swarm(a: Dictionary, rng: RandomNumberGenerator) -> void:
	var verts := PackedVector3Array()
	var colors := PackedColorArray()
	var corners := PackedVector2Array()
	var order := PackedInt32Array()
	for thread in KRILL_THREADS:
		for i in KRILL:
			var colour := Color(thread / 32.0, (i + rng.randf()) / KRILL, rng.randf(), rng.randf())
			var base := verts.size()
			for corner: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1)]:
				verts.append(Vector3.ZERO)
				colors.append(colour)
				corners.append(corner)
			order.append_array([base, base + 1, base + 2, base, base + 2, base + 3])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = colors
	arrays[Mesh.ARRAY_TEX_UV] = corners
	arrays[Mesh.ARRAY_INDEX] = order
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var shrimp := MeshInstance3D.new()
	shrimp.mesh = mesh
	shrimp.custom_aabb = AABB(Vector3(-160.0, -20.0, -280.0), Vector3(320.0, 40.0, 320.0))
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/legends/krill.gdshader")
	mat.render_priority = -23      # over the animal, under the air
	_give(mat, {"own": a.own, "mouth_m": 0.96 * a.k.unit, "moving": 0.0 if Game.settings.reduce_motion else 1.0})
	shrimp.material_override = mat
	shrimp.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	(a.body as MeshInstance3D).add_child(shrimp)
	a.krill = mat


func _place(anchor: Dictionary) -> Node3D:
	var node := Node3D.new()
	node.transform = Transform3D(Basis(anchor.east, anchor.dir, -(anchor.north as Vector3)).scaled_local(Vector3.ONE * _metre), anchor.dir * float(anchor.radius))
	add_child(node)
	return node


func _hips(kind: String) -> PackedVector3Array:
	var out := PackedVector3Array()
	for h: Vector3 in HIPS.get(kind, []):
		out.append(h)
		out.append(Vector3(-h.x, h.y, h.z))
	while out.size() < 12:
		out.append(Vector3.ZERO)
	return out


# --- What it does -------------------------------------------------------------------------------------

# Its round about the anchor (metres east, north) after so many metres.
func _path(a: Dictionary, walked: float) -> Vector2:
	var t: float = walked / a.k.loop
	var o: float = a.own
	if a.has("bank"):      # up and down the water's edge
		var out: Vector2 = a.bank
		return (Vector2(out.y, -out.x) * cos(t) + out * (0.10 * sin(t) + 0.05 * sin(2.0 * t + o))) * float(a.k.loop)
	return Vector2(cos(t) * (1.0 + 0.20 * sin(2.0 * t + o)), sin(t) * (1.0 + 0.16 * cos(3.0 * t + o))) * float(a.loop if a.has("loop") else a.k.loop)


func _live(a: Dictionary, delta: float, frame: float, slow: bool, sun: Vector3) -> void:
	a.show = move_toward(a.show, 1.0 if slow else 0.0, frame / 0.8)
	var eye: Vector3 = main.rig.eye()
	var body: MeshInstance3D = a.body
	var near: bool = eye.distance_to(a.dir * a.radius) * _km < SEEN_KM * 1.3
	(a.node as Node3D).visible = a.show > 0.0 and near
	if not (a.node as Node3D).visible:
		return
	var k: Dictionary = a.k
	var unit: float = k.unit
	var size: float = a.size
	var night := smoothstep(0.02, -0.08, (a.dir as Vector3).dot(sun))
	# What it is at, by its own clock.
	var want := {"effort": 1.0, "act": 0.0, "sink": 0.0}
	var c := 0.0
	match a.kind:
		"furrowback":
			c = fposmod((_clock + a.own) / 150.0, 1.0)
			want.sink = 0.055 * unit + 0.36 * unit * smoothstep(0.78, 0.84, c) * (1.0 - smoothstep(0.93, 0.99, c))
		"trenchweaver":
			c = fposmod((_clock + a.own) / 170.0, 1.0)
			var under := smoothstep(0.70, 0.78, c) * (1.0 - smoothstep(0.92, 0.99, c))
			want = {"effort": 1.0, "act": 1.0 - under, "sink": lerpf(0.075, 1.15, under) * unit}
		"floewinder":
			c = fposmod((_clock + a.own) / 95.0, 1.0)
			var under := smoothstep(0.72, 0.79, c) * (1.0 - smoothstep(0.93, 0.99, c))
			var up := smoothstep(0.18, 0.26, c) * (1.0 - smoothstep(0.50, 0.58, c))
			want = {"effort": 1.0 - 0.85 * up, "act": up, "sink": lerpf(0.055, 1.2, under) * unit}
		"veilwing":
			c = fposmod((_clock + a.own) / 26.0, 1.0)
			want.effort = smoothstep(0.0, 0.06, c) * (1.0 - smoothstep(0.26, 0.36, c))
		"mirewallow":
			c = fposmod((_clock + a.own) / 120.0, 1.0)
			want = {"effort": 1.0 - smoothstep(0.42, 0.50, c) * (1.0 - smoothstep(0.92, 1.0, c)), "act": 0.0, "sink": 0.04 * unit + 0.10 * unit * smoothstep(0.50, 0.60, c) * (1.0 - smoothstep(0.88, 0.96, c))}
		"ornadon":
			c = fposmod((_clock + a.own) / 100.0, 1.0)
			var feeding := smoothstep(0.30, 0.40, c) * (1.0 - smoothstep(0.93, 1.0, c))
			want = {"effort": 1.0 - feeding, "act": feeding, "sink": 0.0}
		"gloamstrider":
			want.effort = night      # by day it keeps to the dark of the mouth
			if Game.soundscape and not Game.settings.reduce_motion:
				want.act = Game.soundscape.call_position(body.get_instance_id())
		"beyunga":
			c = fposmod((_clock + a.own) / 420.0, 1.0)
			var under := smoothstep(0.80, 0.87, c) * (1.0 - smoothstep(0.93, 0.99, c))
			want = {"effort": 0.6, "act": 0.0, "sink": lerpf(0.045, 0.85, under) * unit}
	for key in want:
		a[key] = want[key]
	var moved: float = k.pace * a.effort * delta * (0.5 + 0.5 * size)
	if a.kind == "veilwing":
		moved = k.pace * delta
		a.gait += delta * 0.42 * a.effort
	else:
		a.gait += moved / (k.stride * size)
	a.walked += moved
	var at := _path(a, a.walked)
	var ahead := (_path(a, a.walked + 2.0) - at).normalized()
	if a.kind == "gloamstrider":
		var out := smoothstep(0.0, 1.0, night)
		at = (a.door as Vector2).lerp(a.yard + at, out)
		ahead = ((a.facing as Vector2).lerp(ahead, out)).normalized()
	var shifted := not at.is_equal_approx(a.at)
	a.at = at
	a.heading = ahead
	if a.stamp != _stamp():
		_stand(a, at, ahead)      # the ground itself was drawn anew: go with it at once
		a.lift = a.lift_to
		a.tilt = a.tilt_to
		if a.has("rocks"):
			_lay_rocks(a)
		if a.has("pools"):
			_lay_pools(a)
	elif moved > 0.0 or shifted:      # the sun can bring it out even while the clock is stopped
		_stand(a, at, ahead)
	var ease_in := 1.0 - exp(-3.0 * frame)
	a.lift = lerpf(a.lift, a.lift_to, ease_in)
	a.tilt = (a.tilt as Vector3).lerp(a.tilt_to, ease_in).normalized()
	var up: Vector3 = a.tilt
	var forward := Vector3(ahead.x, 0.0, -ahead.y)
	forward = (forward - up * forward.dot(up)).normalized()
	if a.kind == "veilwing":      # it leans into its turn
		var turning := ahead.angle_to((_path(a, a.walked + 12.0) - at).normalized())
		up = up.rotated(forward, clampf(-turning * 7.0, -0.55, 0.55))
	body.transform = Transform3D(Basis(forward.cross(up).normalized(), up, -forward).scaled_local(Vector3.ONE * size),
		Vector3(at.x, a.lift - (0.0 if a.sea else a.sink * size), -at.y))
	var mat: ShaderMaterial = a.mat
	_give(mat, {"gait": a.gait, "effort": a.effort, "act": a.act, "shown": a.show, "sun_ws": sun, "up_ws": a.dir, "day_night": main.globe.day_night_shown})
	if a.has("snow"):
		_give(a.snow, {"shown": a.show, "sun_ws": sun, "up_ws": a.dir, "day_night": main.globe.day_night_shown})
	if a.sea:
		var inside := body.global_transform.affine_inverse() * (main.rig.camera as Camera3D).global_position
		_give(mat, {"sink": a.sink, "eye_m": inside})
		_wet(a, at, ahead, sun)
		if a.has("krill"):      # they are left behind when it dives
			_give(a.krill, {"shown": a.show * (1.0 - smoothstep(0.08 * unit, 0.20 * unit, a.sink)), "sun_ws": sun, "up_ws": a.dir, "day_night": main.globe.day_night_shown})
	else:
		mat.set_shader_parameter("low", a.sink if a.kind in ["furrowback", "mirewallow"] else -100.0)
		if a.kind == "mirewallow":
			mat.set_shader_parameter("cling", Color(0.16, 0.12, 0.075))
		elif a.kind == "furrowback":
			mat.set_shader_parameter("cling", Color(0.80, 0.62, 0.42))
	for r: Array in a.get("rocks", []):
		_give(r[0].material_override, {"sun_ws": sun, "up_ws": a.dir, "day_night": main.globe.day_night_shown})
	for p: Array in a.get("pools", []):
		_give(p[0].material_override, {"shown": a.show, "sun_ws": sun, "up_ws": a.dir, "day_night": main.globe.day_night_shown})
	if k.has("track"):
		_trail(a, sun)


func _stamp() -> int:
	return main.region_view.terrain_revision * 1000 + int(main.globe.exaggeration_now * 10.0)


# On the land under it: its height and lean, from the ground beneath its two ends and its sides.
func _stand(a: Dictionary, at: Vector2, ahead: Vector2) -> void:
	a.stamp = _stamp()
	if a.sea:
		return
	var half: float = 0.30 * a.k.unit * 2.0 * a.size
	var side := Vector2(ahead.y, -ahead.x)
	var h := _heights(a, PackedVector2Array([at + ahead * half, at - ahead * half, at + side * half * 0.6, at - side * half * 0.6, at]))
	var fore := (h[0] - h[1]) / (2.0 * half)
	var across := (h[2] - h[3]) / (1.2 * half)
	var up := Vector3(-(ahead.x * fore + side.x * across), 1.0, ahead.y * fore + side.y * across).normalized()
	var high := (h[0] + h[1] + h[2] + h[3] + 2.0 * h[4]) / 6.0
	if a.kind == "veilwing":
		up = Vector3.UP
		a.over = 58.0 + 14.0 * sin(_clock * 0.11 + a.own)
		high = maxf(maxf(h[0], h[1]), h[4]) + a.over
	a.lift_to = high
	a.tilt_to = up


# --- What it leaves -----------------------------------------------------------------------------------

func _trail(a: Dictionary, sun: Vector3) -> void:
	var track: Vector2 = a.k.track
	var front: float = a.walked - 0.42 * a.k.unit * a.size
	if a.get("ribbon") == null:
		a.ribbon = _ribbon_node(a.node, a.kind, track.x * a.size)
		a.ribbon.material_override.set_shader_parameter("silt", 1.0 if a.has("bank") else 0.0)
	if absf(front - float(a.get("front", -1e9))) > STEP_M or a.get("ribbon_stamp", -1) != a.stamp:
		a.front = front
		a.ribbon_stamp = a.stamp
		var line := PackedVector2Array()
		var n := int(track.y / STEP_M)
		for i in n + 1:
			line.append(_path(a, front - track.y + i * STEP_M))
		(a.ribbon as MeshInstance3D).mesh = _ribbon(a, line, front - track.y, track.x * a.size)
		_give(a.ribbon.material_override, {"from_m": front - track.y, "long_m": track.y})
	_give(a.ribbon.material_override, {"shown": a.show, "sun_ws": sun, "up_ws": a.dir, "day_night": main.globe.day_night_shown})


func _ribbon_node(parent: Node3D, kind: String, half: float) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/legends/track.gdshader")
	mat.render_priority = -30          # before the air, which then hazes it with the land
	var k: Dictionary = KINDS[kind]
	_give(mat, {"kind": ORDER.find(kind), "half_m": half, "stride_m": k.stride * half / k.track.x, "noise_tex": main.globe.terrain_noise()})
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(node)
	return node


# A strip laid over the land along a line (metres east, north).
func _ribbon(anchor: Dictionary, line: PackedVector2Array, from_m: float, half: float) -> ArrayMesh:
	var places := PackedVector2Array()
	for i in line.size():
		var way := (line[mini(i + 1, line.size() - 1)] - line[maxi(i - 1, 0)]).normalized()
		var side := Vector2(way.y, -way.x)
		for j in ACROSS + 1:
			places.append(line[i] + side * half * (2.0 * j / ACROSS - 1.0))
	var h := _heights(anchor, places)
	var verts := PackedVector3Array()
	var uvs := PackedVector2Array()
	var tangents := PackedFloat32Array()
	var normals := PackedVector3Array()
	var index := PackedInt32Array()
	for i in line.size():
		var way := (line[mini(i + 1, line.size() - 1)] - line[maxi(i - 1, 0)]).normalized()
		for j in ACROSS + 1:
			var p := i * (ACROSS + 1) + j
			verts.append(Vector3(places[p].x, h[p] + 0.15, -places[p].y))
			uvs.append(Vector2(from_m + i * STEP_M, 2.0 * j / ACROSS - 1.0))
			normals.append(Vector3.UP)
			tangents.append_array([way.x, 0.0, -way.y, 1.0])
			if i > 0 and j > 0:
				index.append_array([p - ACROSS - 2, p - 1, p - ACROSS - 1, p - ACROSS - 1, p - 1, p])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_TANGENT] = tangents
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_INDEX] = index
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# A flat square on the sea, `reach` metres to each side.
func _mark(parent: Node3D, mode: int, reach: float, order: int, values := {}) -> MeshInstance3D:
	if _square == null:
		_square = ArrayMesh.new()
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3(-1, 0, -1), Vector3(1, 0, -1), Vector3(1, 0, 1), Vector3(-1, 0, 1)])
		arrays[Mesh.ARRAY_NORMAL] = PackedVector3Array([Vector3.UP, Vector3.UP, Vector3.UP, Vector3.UP])
		arrays[Mesh.ARRAY_TEX_UV] = PackedVector2Array([Vector2(-1, 1), Vector2(1, 1), Vector2(1, -1), Vector2(-1, -1)])
		arrays[Mesh.ARRAY_INDEX] = PackedInt32Array([0, 1, 2, 0, 2, 3])
		_square.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var node := MeshInstance3D.new()
	node.mesh = _square
	node.scale = Vector3(reach, 1.0, reach)
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/legends/water_mark.gdshader")
	mat.render_priority = order
	_give(mat, {"mode": mode, "reach_m": reach, "noise_tex": main.globe.terrain_noise()})
	_give(mat, values)
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(node)
	return node


func _sea_marks(a: Dictionary, rng: RandomNumberGenerator) -> void:
	var body: Vector3 = a.k.body
	if a.kind == "beyunga":     # what it stirs up feeds a bloom that follows it
		a.marks.append(_mark(a.node, 2, 1500.0, -29, {"stain": Color(0.07, 0.27, 0.27), "own": a.own}))
	elif a.kind == "floewinder":
		if _ice(a.dir) > 0.4:
			a.loop = 21.0
		a.marks.append(_mark(a.node, 1, 170.0, -28, {"own": a.own}))
		_old_holes(a.node, a.marks, rng, 5)
	a.about = _mark(a.node, 0, 34.0 + 4.5 * body.y * a.size, -26, {"body_m": Vector2(body.x, body.y) * a.size, "ahead_m": body.z * a.size, "own": a.own, "wake": a.k.get("wake", 1.0)})


func _old_holes(node: Node3D, marks: Array, rng: RandomNumberGenerator, count: int) -> void:
	var way := rng.randf() * TAU
	for i in count:
		var out := 260.0 + 310.0 * i * rng.randf_range(0.8, 1.2)
		way += rng.randf_range(-0.35, 0.35)
		var hole := _mark(node, 1, rng.randf_range(76.0, 110.0), -28, {"own": rng.randf() * 90.0, "refrozen": clampf(0.35 + 0.15 * i, 0.0, 0.95)})
		hole.position = Vector3(cos(way) * out, 0.0, sin(way) * out)
		marks.append(hole)


# How much of the sea is frozen there this season, 0..1, looked up once a second.
func _ice(dir: Vector3) -> float:
	return float(main.sim.cell_info(main.sim.cell_at(dir)).get("ice", 0.0))


func _ice_shown(a: Dictionary) -> float:
	if a.kind != "floewinder":
		return 1.0
	if Time.get_ticks_msec() > a.get("ice_ms", 0):
		a.ice_ms = Time.get_ticks_msec() + 1000
		a.ice = smoothstep(0.30, 0.50, _ice(a.dir))
	return a.ice


func _wet(a: Dictionary, at: Vector2, ahead: Vector2, sun: Vector3) -> void:
	var about: MeshInstance3D = a.about
	about.transform = Transform3D(Basis(Vector3(ahead.y, 0, ahead.x), Vector3.UP, Vector3(-ahead.x, 0, ahead.y)).scaled_local(Vector3(about.scale.x, 1.0, about.scale.x)), Vector3(at.x, 0.0, -at.y))
	var top: float = {"trenchweaver": 0.175, "floewinder": 0.25, "beyunga": 0.19}[a.kind] * a.k.unit
	var out := smoothstep(0.0, 0.4, (top - a.sink) / top)
	_give(about.material_override, {"broken": out, "speed": a.k.pace * a.effort, "shown": a.show, "sun_ws": sun, "up_ws": a.dir})
	if Time.get_ticks_msec() > a.get("haze_ms", 0):
		a.haze_ms = Time.get_ticks_msec() + 500
		_give(a.mat, {"uncharted": main.globe.haze_at(a.dir), "by_land": GraphicsQuality.level() == GraphicsQuality.HIGH and main.region_view.terrain_at(a.dir)})
	for m: MeshInstance3D in a.marks:
		_give(m.material_override, {"shown": a.show * _ice_shown(a), "sun_ws": sun, "up_ws": a.dir})


# Its home in the rock, the mouth turned downhill.
func _cave(a: Dictionary, rng: RandomNumberGenerator) -> void:
	var span := 12.0 * CAVE_SCALE
	var h := _heights(a, PackedVector2Array([Vector2(span, 0), Vector2(-span, 0), Vector2(0, span), Vector2(0, -span)]))
	var down := Vector2(h[1] - h[0], h[3] - h[2])
	var facing := down.normalized() if down.length() > 0.4 else Vector2.RIGHT.rotated(rng.randf() * TAU)
	a.facing = facing
	a.door = facing * 7.1 * CAVE_SCALE      # the rear knees clear the overhang
	a.yard = facing * 19.0 * CAVE_SCALE
	a.rocks = [[_still(a.node, "cave_mouth", CAVE_SCALE), Vector2.ZERO, facing, 0.6]]
	# The outcrop it opens in runs on along the slope, lower and lower, farther to one side than the other:
	# (metres to the side, back from the mouth, size, how deep it sits).
	var side := Vector2(facing.y, -facing.x) * (1.0 if rng.randf() < 0.5 else -1.0)
	for r: Array in [[5.5, 1.5, 0.95, 1.8], [10.5, 3.5, 0.75, 2.0], [15.5, 3.0, 0.5, 1.4], [-4.5, 3.5, 0.6, 1.7], [1.5, 6.5, 0.9, 2.6]]:
		var size: float = r[2] * rng.randf_range(0.85, 1.15)
		a.rocks.append([_still(a.node, "cave_mouth", size * CAVE_SCALE), CAVE_SCALE * (side * (r[0] + rng.randf_range(-0.8, 0.8)) - facing * (r[1] + rng.randf_range(-0.8, 0.8))),
			(-facing).rotated(rng.randf_range(-0.8, 0.8)), r[3]])
	_lay_rocks(a)


func _lay_rocks(a: Dictionary) -> void:
	for r: Array in a.rocks:
		_lay(a, r[0], r[1], r[2], r[3])


# A thing that lies on the ground and does not move.
func _still(parent: Node3D, what: String, size: float) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = _mesh(what)
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/legends/beast.gdshader")
	_give(mat, {"kind": 8, "unit": 1.0, "noise_tex": main.globe.terrain_noise(), "hips": _hips("")})
	node.material_override = mat
	node.scale = Vector3.ONE * size
	parent.add_child(node)
	return node


func _lay(anchor: Dictionary, node: MeshInstance3D, at: Vector2, facing: Vector2, sunk: float) -> void:
	var half := 0.3 * node.mesh.get_aabb().size.z * node.scale.x
	var side := Vector2(facing.y, -facing.x)
	var h := _heights(anchor, PackedVector2Array([at + facing * half, at - facing * half, at + side * half, at - side * half]))
	var fore := (h[0] - h[1]) / (2.0 * half)
	var across := (h[2] - h[3]) / (2.0 * half)
	var up := Vector3(-(facing.x * fore + side.x * across), 1.0, facing.y * fore + side.y * across).normalized()
	var forward := Vector3(facing.x, 0.0, -facing.y)
	forward = (forward - up * forward.dot(up)).normalized()
	var size := node.scale.x
	node.transform = Transform3D(Basis(forward.cross(up), up, -forward).scaled_local(Vector3.ONE * size), Vector3(at.x, (h[0] + h[1] + h[2] + h[3]) * 0.25 - sunk * size, -at.y))


# Traces where something was met, with nothing there now, and bones people have found.
func _trace(row: Dictionary) -> Dictionary:
	var kind: String = row.kind
	var k: Dictionary = KINDS[kind]
	var bones: bool = row.what == "bones"
	if bones and kind in ["trenchweaver", "gloamstrider"]:
		return {}      # a ring in a cliff, a leg in a cave's wall: too small to be seen from here
	var remains := "ornadon" if kind == "ornadon" else "bones"      # that one leaves its dome
	if bones and _mesh(remains) == null:
		return {}
	if kind == "gloamstrider" and not bones and _mesh("cave_mouth") == null:
		return {}
	var rng := RandomNumberGenerator.new()
	rng.seed = hash(row.key)
	var t := _anchor(_spot(row.at, "bones" if bones else kind, rng))
	if bones and main.sim.ground_height_m(t.dir) < 1.0:
		return {}
	t.merge({"kind": kind, "k": k, "own": rng.randf() * 600.0, "show": 0.0, "marks": [], "stamp": _stamp()})
	t.worn = 0.0 if bones else clampf(0.15 + float(row.years) * 0.85, 0.0, 1.0)
	t.node = _place(t)
	if bones:
		var length: float = SimCore.beast_kinds()[ORDER.find(kind)].length_m
		t.rocks = [[_still(t.node, remains, 1.0 if remains == kind else length * 0.085), Vector2.ZERO, Vector2.RIGHT.rotated(rng.randf() * TAU), 11.0 if remains == kind else -0.15]]
		_lay_rocks(t)
	elif k.has("track"):
		t.ribbon = _ribbon_node(t.node, kind, k.track.x)
		if kind == "mirewallow":
			_bank(t)
		_lay_track(t)
		if kind == "mirewallow":
			_pools(t, rng)
	elif kind == "gloamstrider":
		_cave(t, rng)
	elif kind == "floewinder":
		_old_holes(t.node, t.marks, rng, 4)
	elif kind == "beyunga":
		t.marks.append(_mark(t.node, 2, 1300.0, -29, {"stain": Color(0.07, 0.27, 0.27), "own": t.own}))
	return t


# The way off the river it lives by, if it does.
func _bank(a: Dictionary) -> void:
	var river: Array = main.sim.river_nearest(a.dir)
	if float(river[0]) < float(river[3]) + 0.05:
		var out: Vector3 = river[1]
		a.bank = Vector2(out.dot(a.east), out.dot(a.north)).normalized()


# The pools it lies in, along its round.
func _pools(a: Dictionary, rng: RandomNumberGenerator) -> void:
	a.pools = []
	for i in 3 if a.has("bank") else 4:
		var node := _ribbon_node(a.node, a.kind, rng.randf_range(24.0, 34.0) if a.has("bank") else rng.randf_range(34.0, 52.0))
		node.material_override.render_priority = -31      # under its trail
		a.pools.append([node, (i + rng.randf_range(-0.25, 0.25)) * TAU * float(a.k.loop) / 4.0, rng.randf_range(80.0, 130.0) * (0.6 if a.has("bank") else 1.0), rng.randf() * TAU])
	_lay_pools(a)


func _lay_pools(a: Dictionary) -> void:
	for p: Array in a.pools:
		var mat: ShaderMaterial = p[0].material_override
		var half: float = mat.get_shader_parameter("half_m")
		var way := Vector2.RIGHT.rotated(p[3])
		var at := _path(a, p[1])
		if a.has("bank"):      # just behind the water's edge, lying along it
			way = Vector2(a.bank.y, -a.bank.x).rotated(0.25 * sin(p[3]))
			at = way * at.dot(way) + (a.bank as Vector2) * (half + 19.0)
		var line := PackedVector2Array()
		var n := int(p[2] / STEP_M)
		for i in n + 1:
			line.append(at + way * STEP_M * (i - n * 0.5))
		(p[0] as MeshInstance3D).mesh = _ribbon(a, line, p[1], half)
		_give(mat, {"from_m": p[1], "long_m": n * STEP_M, "pool": 1.0, "worn": float(a.get("worn", 0.0))})


func _lay_track(t: Dictionary) -> void:
	var track: Vector2 = t.k.track
	var line := PackedVector2Array()
	for i in int(track.y / STEP_M) + 1:
		line.append(_path(t, i * STEP_M))
	(t.ribbon as MeshInstance3D).mesh = _ribbon(t, line, 0.0, track.x)
	_give(t.ribbon.material_override, {"from_m": 0.0, "long_m": track.y, "worn": t.worn, "silt": 1.0 if t.has("bank") else 0.0})


func _keep(t: Dictionary, frame: float, slow: bool, sun: Vector3) -> void:
	t.show = move_toward(t.show, 1.0 if slow or t.has("rocks") else 0.0, frame / 0.8)
	(t.node as Node3D).visible = t.show > 0.0
	if t.stamp != _stamp():
		t.stamp = _stamp()
		if t.has("ribbon"):
			_lay_track(t)
			if t.has("pools"):
				_lay_pools(t)
		elif t.has("rocks"):
			_lay_rocks(t)
	var light := {"shown": t.show, "sun_ws": sun, "up_ws": t.dir, "day_night": main.globe.day_night_shown}
	if t.has("ribbon"):
		_give(t.ribbon.material_override, light)
	for p: Array in t.get("pools", []):
		_give(p[0].material_override, light)
	for r: Array in t.get("rocks", []):
		_give(r[0].material_override, light)
	for m: MeshInstance3D in t.marks:
		_give(m.material_override, light)
		m.material_override.set_shader_parameter("shown", t.show * _ice_shown(t))


# --- Loading --------------------------------------------------------------------------------------------

# A model by name; null while it is being read, off the main thread.
func _mesh(what: String) -> Mesh:
	if _meshes.get(what) != null:
		return _meshes[what]
	var path := "res://assets/art/legends/%s.glb" % what
	if not _meshes.has(what):
		_meshes[what] = null
		ResourceLoader.load_threaded_request(path)
		return null
	if ResourceLoader.load_threaded_get_status(path) != ResourceLoader.THREAD_LOAD_LOADED:
		return null
	var scene: Node = (ResourceLoader.load_threaded_get(path) as PackedScene).instantiate()
	var found := scene.find_children("*", "MeshInstance3D", true, false)
	_meshes[what] = (found[0] as MeshInstance3D).mesh if not found.is_empty() else null
	scene.free()
	return _meshes[what]


static func _give(mat: ShaderMaterial, values: Dictionary) -> void:
	for key in values:
		mat.set_shader_parameter(key, values[key])


# The animals drawn now: for the scripted pictures and the tests. {kind, dir, at (their place now), show, sink}
func standing() -> Array:
	var out := []
	for a: Dictionary in _animals.values():
		out.append({"kind": a.kind, "dir": a.dir, "show": a.show, "sink": a.sink, "act": a.act, "node": a.body, "size": a.size})
	return out
