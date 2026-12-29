# The legendary biomes as they are drawn: where each lies, for the ground's shaders (wonders.gdshaderinc) and
# for the plants, stones and groves that stand on it (scenery_view.gd, grove_view.gd). All of them read one
# small map a region (SimCore.wonder_maps), so the glass wood seen from orbit is the wood one walks in.
#
# A player is told none of this. There is no marker, no count and no list of them anywhere in the game: this
# only paints the country as it is.
class_name WondersView
extends RefCounted

enum { GLASSWOOD = 0, MIRROR_BASIN = 8 }     # wonders::Kind
const MOST := 3                              # as the shader has it
const SIZE := 320                            # a map's side in pixels: about 2 km each
const GLASS_ROW := 15                        # the glass wood's row in the scenery's tables of biomes
const LOOK_MS := 500                         # how often the land they hold is looked at again
const FLOOD_PER_S := 0.10                    # the season's water rises and falls no faster than this: at years a second it stays near its mean

var main: Node
var maps: Array = []                         # as SimCore gives them; replaced whole, never changed, so a worker may keep it
var serial := 0                              # counts up when what stands on the land should be placed anew
var _key := 0
var _asked_ms := 0
var _task := -1
var _job := {}
var _stood := {}                             # region -> km2 when the plants were last placed
var hidden_for_test := false:   # the land as it would be drawn with none of them, to compare pictures and frame times
	set(value):
		if value != hidden_for_test:
			hidden_for_test = value
			_key = -1
var flood_hold := -1.0      # the season's water, held by the developers' pictures
var _flood := PackedFloat32Array([0.0, 0.0, 0.0])
var _flood_sent := PackedFloat32Array([-1.0, -1.0, -1.0])
var _tick_ms := 0


func setup(main_node: Node) -> void:
	main = main_node


# Once a frame, before the views that read it.
func update() -> void:
	var now := Time.get_ticks_msec()
	if _task >= 0 and WorkerThreadPool.is_task_completed(_task):
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		_take(_job)
	if _task < 0 and now - _asked_ms >= LOOK_MS:
		_asked_ms = now
		var key: int = main.sim.wonder_key()
		if key != _key:
			_key = key
			_job = {"sim": main.sim, "maps": []}
			var job := _job
			var none := hidden_for_test
			_task = WorkerThreadPool.add_task(func(): job["maps"] = [] if none else job["sim"].wonder_maps(SIZE), false, "legendary biomes")
	_tide(now)


func busy() -> bool:
	return _task >= 0 or main.sim.wonder_key() != _key


func finish() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func _take(job: Dictionary) -> void:
	var before := maps.map(func(m: Dictionary) -> Vector3: return m["heart"])
	maps = (job["maps"] as Array).slice(0, MOST)
	if maps.map(func(m: Dictionary) -> Vector3: return m["heart"]) != before:
		settle()      # other regions: their water as it is. The same ones, larger or smaller, keep the slow tide
	var globe: Node = main.globe
	if maps.is_empty():
		globe._set_surface("wonder_count", 0)
	else:
		var layers: Array[Image] = []
		var hearts: Array[Vector4] = []
		var easts: Array[Vector4] = []
		for i in MOST:
			var m: Dictionary = maps[mini(i, maps.size() - 1)]
			var h: Vector3 = m["heart"]
			var e: Vector3 = m["east"]
			layers.append(Image.create_from_data(int(m["size"]), int(m["size"]), false, Image.FORMAT_R8, m["map"]))
			hearts.append(Vector4(h.x, h.y, h.z, m["reach"]))
			easts.append(Vector4(e.x, e.y, e.z, m["kind"]))
		var tex := Texture2DArray.new()
		tex.create_from_images(layers)
		globe._set_surface("wonder_map", tex)
		globe._set_surface("wonder_heart", hearts)
		globe._set_surface("wonder_east", easts)
		globe._set_surface("wonder_count", maps.size())
	# The plants are placed anew only when a region is new, gone, or a twentieth larger or smaller.
	var stood := {}
	for m in maps:
		stood[m["id"]] = m["km2"]
	var moved := stood.size() != _stood.size()
	for id in stood:
		moved = moved or not _stood.has(id) or absf(float(stood[id]) - float(_stood[id])) > 0.05 * float(_stood[id])
	if moved:
		_stood = stood
		serial += 1


func _water(m: Dictionary) -> float:
	if int(m["kind"]) != MIRROR_BASIN:
		return 0.0
	return float(main.sim.wonder_flood(m["heart"])) if flood_hold < 0.0 else flood_hold


func _tide(now: int) -> void:
	var dt := minf((now - _tick_ms) * 0.001, 0.25)
	_tick_ms = now
	if maps.is_empty():
		return
	var moved := false
	for i in mini(maps.size(), MOST):
		_flood[i] = move_toward(_flood[i], _water(maps[i]), FLOOD_PER_S * dt)
		moved = moved or absf(_flood[i] - _flood_sent[i]) > 0.004
	if moved:
		_flood_sent = _flood.duplicate()
		var states: Array[Vector4] = []
		for i in MOST:
			states.append(Vector4(_flood[i], 0.0, 0.0, 0.0))
		main.globe._set_surface("wonder_state", states)


# The season's water as it is now, at once: for a world just shown, and for pictures.
func settle() -> void:
	for i in mini(maps.size(), MOST):
		_flood[i] = _water(maps[i])


# What holds a place: (its kind, how fully 0 to 1), kind -1 for none. Pure, so a worker may ask it of the maps
# it was handed. The same reading as wonders.gdshaderinc's `wonder_here`.
static func at(from: Array, dir: Vector3) -> Vector2:
	for m: Dictionary in from:
		var heart: Vector3 = m["heart"]
		if dir.dot(heart) <= 0.0:
			continue
		var reach: float = m["reach"]
		var x := dir.dot(m["east"]) / reach
		var y := dir.dot(m["north"]) / reach
		if absf(x) >= 1.0 or absf(y) >= 1.0:
			continue
		var size: int = m["size"]
		var bytes: PackedByteArray = m["map"]
		var u := clampf((x * 0.5 + 0.5) * size - 0.5, 0.0, size - 1.001)
		var v := clampf((y * 0.5 + 0.5) * size - 0.5, 0.0, size - 1.001)
		var i := int(u)
		var j := int(v)
		var fu := u - i
		var fv := v - j
		var hold := lerpf(lerpf(bytes[j * size + i], bytes[j * size + i + 1], fu),
			lerpf(bytes[(j + 1) * size + i], bytes[(j + 1) * size + i + 1], fu), fv) / 255.0
		if hold > 0.004:
			return Vector2(m["kind"], hold)
	return Vector2(-1.0, 0.0)


# Whether any of them comes within `km` of a tile's middle, so a tile far from all of them asks nothing more.
static func near(from: Array, centre: Vector3, reach: float) -> Array:
	return from.filter(func(m): return centre.angle_to(m["heart"]) < asin(minf(float(m["reach"]) * 1.4143, 1.0)) + reach)
