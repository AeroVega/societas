# The planet's storms, as every part of the picture reads them (climate/storms.h through SimCore.weather_frame).
# Once a drawn frame it moves the sky's clock on and takes the storms alive; the cloud shell, the air close to
# the land and the sounds all read `frame` or `at()`, so a storm seen from orbit is the one met on the ground.
# Nothing here decides anything about the world: the simulation never asks what is drawn.
#
# For the cloud shell (sky_storms.gdshaderinc) it hands the storms over as a small table of their rows and a
# coarse index of which rows may reach each patch of the planet, and it strikes the lightning.
class_name WeatherView
extends Node3D

const STRIDE := 20          # SimCore.weather_frame's floats a storm
const ROWS := 128           # storms the sky can show at once
const INDEX_W := 128        # sky_storms.gdshaderinc's INDEX_W, INDEX_H: patches of 2.8 degrees
const INDEX_H := 64
const SLOTS := 8            # rows a patch can name
const MARGIN := 0.035       # radians a patch's list reaches past a storm, so that it may move before the lists are redrawn
const MOVED := 0.025        # and how far it moves before they are
# How far past its radius each kind still draws something (the cyclone's turning of the cloud round it and its
# outflow, the front's trailing moisture), by kind.
const REACH: Array[float] = [1.6, 1.6, 1.25, 1.25, 1.2, 1.2, 1.05]

# Turning. A cyclone's bands come round once in two days of its own time: at a day a second that is filaments
# sweeping past four times a second, which flashes. The sky turns them no faster than this; at the slower
# speeds they stand exactly where the simulation has them.
const MAX_TURN := 0.8       # radians a second

# Lightning.
const STROKES := 24         # alight at once (sky_storms.gdshaderinc)
const RATE := 1.5           # strokes a second in a storm with the most lightning
const APART_S := 0.42       # one storm, or one place, at least this long between strokes: never near three flashes a second
const RISE_S := 0.07
const FALL_S := 0.22
const LIFE_S := 1.0
const NEARBY := 0.022       # radians: two strokes this close are one place
const FAST_RATE := 0.35     # the sample of the season shown in fast time strikes this much less often

var main: Node
# {count, data (STRIDE floats each), ids, years, live, fade}: see sim_core.h.
var frame := {"count": 0, "data": PackedFloat32Array(), "ids": PackedInt64Array(), "years": 0.0, "live": true, "fade": 1.0}
var hold_flash := false     # for pictures: every storm with lightning holds a few strokes alight (paused or not)

var _rows_image: Image
var _rows: ImageTexture
var _index_image: Image
var _index: ImageTexture
var _index_bytes := PackedByteArray()
var _sent := PackedFloat32Array()    # the rows last uploaded
var _given := PackedFloat32Array()   # the frame's rows they were made from
var _turns := {}            # storm id -> Vector2: how far its bands were said to have turned, and how far they are drawn
var _indexed_ids := PackedInt64Array()
var _indexed := PackedFloat32Array() # the rows the index was drawn from
var _count := -1
var _detail := -1.0
var _calm := -1.0

var _rng := RandomNumberGenerator.new()
var _clock := 0.0           # seconds of strokes: stands while time does
var _next := {}             # storm id -> when it strikes again
var _strokes: Array[Dictionary] = []   # {at, born, radius, seed, peak}
var _stroke_at := PackedVector4Array()
var _stroke_size := PackedVector4Array()
var _alight := 0
var _held: Array[Dictionary] = []


func setup(main_node: Node) -> void:
	main = main_node
	name = "Weather"
	_rng.seed = 40961
	_rows_image = Image.create_empty(STRIDE / 4, ROWS, false, Image.FORMAT_RGBAF)
	_rows = ImageTexture.create_from_image(_rows_image)
	_index_bytes.resize(INDEX_W * SLOTS / 4 * INDEX_H * 4)
	_index_image = Image.create_from_data(INDEX_W * SLOTS / 4, INDEX_H, false, Image.FORMAT_RGBA8, _index_bytes)
	_index = ImageTexture.create_from_image(_index_image)
	_stroke_at.resize(STROKES)
	_stroke_size.resize(STROKES)


func advance(delta: float) -> void:
	if main.sim == null:
		return
	frame = main.sim.weather_frame(delta)
	_show(delta)
	_lightning(delta)


# The storms' own weather at a place, now: cloud, clear, rain_mm_h, wind_east, wind_north, top, lightning, dust,
# storm, kind and inside.
func at(direction: Vector3) -> Dictionary:
	return main.sim.weather_at(direction) if main.sim != null else {}


# The storm tables as the cloud shell has them: [rows, index, how many storms]. For the air pass's own
# picture of them (air_view.gd).
func tables() -> Array:
	return [_rows, _index, maxi(_count, 0)]


# Hands the frame's storms to the cloud shell.
func _show(delta: float) -> void:
	var globe: Globe = main.globe
	var detail := float(GraphicsQuality.value("cloud_detail"))
	var first := _count < 0
	if first:
		globe.set_storm_tables(_rows, _index)
	if detail != _detail:
		_detail = detail
		globe.set_sky_detail(detail)
	var count := mini(int(frame["count"]), ROWS)
	var data: PackedFloat32Array = frame["data"]
	if count != _count or data != _given:
		_given = data
		data = _turned_gently(data, count, delta)
		_sent = data
		var bytes := data.to_byte_array()
		bytes.resize(ROWS * STRIDE * 4)
		_rows_image.set_data(STRIDE / 4, ROWS, false, Image.FORMAT_RGBAF, bytes)
		_rows.update(_rows_image)
		if _index_stale(data, count):
			_draw_index(data, count)
		if count != _count:
			_count = count
			globe.set_storm_count(count)


# The rows with the bands' turning held to MAX_TURN.
func _turned_gently(data: PackedFloat32Array, count: int, delta: float) -> PackedFloat32Array:
	var out := data.duplicate()
	var ids: PackedInt64Array = frame["ids"]
	var most := MAX_TURN * delta
	var still: bool = main.state.get("paused", false)
	for i in count:
		var true_turn := data[i * STRIDE + 7]
		var had: Vector2 = _turns.get(ids[i], Vector2(true_turn, true_turn))
		var step := true_turn - had.x
		var shown := had.y
		if still:
			# A jump made while time stands (a picture, a load) is shown as it is.
			shown = true_turn if step != 0.0 else shown
		elif absf(step) > most:
			shown += clampf(step, -most, most)
		else:
			shown += clampf(wrapf(true_turn - shown, -PI, PI), -most, most)
		_turns[ids[i]] = Vector2(true_turn, shown)
		out[i * STRIDE + 7] = shown
	if _turns.size() > ROWS * 2:
		_turns.clear()
	return out


func _index_stale(data: PackedFloat32Array, count: int) -> bool:
	if count != _count or frame["ids"] != _indexed_ids:
		return true
	for i in count:
		var k := i * STRIDE
		var moved := Vector3(data[k] - _indexed[k], data[k + 1] - _indexed[k + 1], data[k + 2] - _indexed[k + 2]).length()
		if moved + maxf(data[k + 3] - _indexed[k + 3], 0.0) * REACH[int(data[k + 4])] > MOVED:
			return true
	return false


# Names, for every patch, the storms that may reach any part of it: the strongest first, so that where more
# than SLOTS meet the faintest are the ones left out.
func _draw_index(data: PackedFloat32Array, count: int) -> void:
	_indexed = data
	_indexed_ids = frame["ids"]
	_index_bytes.fill(0)
	var used := PackedByteArray()
	used.resize(INDEX_W * INDEX_H)
	var order: Array[int] = []
	var weight := PackedFloat32Array()
	for i in count:
		order.append(i)
		var k := i * STRIDE
		var kind := int(data[k + 4])
		weight.append(data[k + 8] * sqrt(data[k + 3]) * (4.0 if kind >= 5 else 2.0 if kind == 0 else 1.0))
	order.sort_custom(func(a, b): return weight[a] > weight[b])
	var tall := PI / INDEX_H
	for i in order:
		var k := i * STRIDE
		var reach := data[k + 3] * REACH[int(data[k + 4])] + MARGIN
		var lat := asin(clampf(data[k + 1], -1.0, 1.0))
		var lon := atan2(-data[k + 2], data[k])
		var from := clampi(int(floor((lat - reach + PI / 2.0) / tall)), 0, INDEX_H - 1)
		var to := clampi(int(floor((lat + reach + PI / 2.0) / tall)), 0, INDEX_H - 1)
		# The latitude where the circle is widest in longitude.
		var widest := asin(clampf(sin(lat) / maxf(cos(reach), 1e-3), -1.0, 1.0))
		for j in range(from, to + 1):
			var low := j * tall - PI / 2.0
			var half := 0.0
			for at: float in [low, low + tall, clampf(widest, low, low + tall)]:
				var here := clampf(at, lat - reach, lat + reach)
				var c := (cos(reach) - sin(here) * sin(lat)) / maxf(cos(here) * cos(lat), 1e-4)
				half = maxf(half, PI if c <= -1.0 else acos(minf(c, 1.0)))
			if absf(lat) + reach >= PI / 2.0 and absf(low + tall * 0.5) + tall >= PI / 2.0 - reach:
				half = PI
			var first := int(floor((lon - half + PI) / TAU * INDEX_W))
			var cells := mini(int(floor((lon + half + PI) / TAU * INDEX_W)) - first + 1, INDEX_W)
			for c in cells:
				var x := posmod(first + c, INDEX_W)
				var patch := j * INDEX_W + x
				var slot := used[patch]
				if slot >= SLOTS:
					continue
				used[patch] = slot + 1
				_index_bytes[patch * SLOTS + slot] = i + 1
	_index_image.set_data(INDEX_W * SLOTS / 4, INDEX_H, false, Image.FORMAT_RGBA8, _index_bytes)
	_index.update(_index_image)


# --- Lightning ------------------------------------------------------------------------------

func _lightning(delta: float) -> void:
	var globe: Globe = main.globe
	var calm: bool = Game.settings.reduce_flashes
	var calm_to := 1.0 if calm else 0.0
	if calm_to != _calm:
		_calm = calm_to
		globe.set_calm_glow(calm_to)
	var still: bool = main.state.get("paused", false)
	if calm or (still and not hold_flash):
		_strokes.clear()
		_next.clear()
	elif not still:
		_clock += delta
		_strike()
	var n := 0
	if hold_flash and not calm:
		for s in _hold():
			n = _put(n, s, 1.0)
	else:
		_held.clear()
		var i := 0
		while i < _strokes.size():
			var age: float = _clock - _strokes[i]["born"]
			if age >= LIFE_S:
				_strokes.remove_at(i)
				continue
			var shine := smoothstep(0.0, RISE_S, age) if age < RISE_S else exp(-(age - RISE_S) / FALL_S) * (1.0 - smoothstep(LIFE_S * 0.7, LIFE_S, age))
			n = _put(n, _strokes[i], shine)
			i += 1
	if n > 0 or _alight > 0:
		_alight = n
		globe.set_strokes(_stroke_at, _stroke_size, n)


func _put(n: int, s: Dictionary, shine: float) -> int:
	if n >= STROKES or shine <= 0.003:
		return n
	var at: Vector3 = s["at"]
	_stroke_at[n] = Vector4(at.x, at.y, at.z, float(s["peak"]) * shine)
	_stroke_size[n] = Vector4(s["radius"], s["seed"], 0.0, 0.0)
	return n + 1


func _strike() -> void:
	var data: PackedFloat32Array = _sent
	var rate := RATE * (1.0 if frame["live"] else FAST_RATE)
	var ids: PackedInt64Array = frame["ids"]
	for i in maxi(_count, 0):
		var k := i * STRIDE
		var power := data[k + 10] * smoothstep(0.05, 0.4, data[k + 8])
		if power <= 0.02:
			continue
		var id := ids[i]
		if not _next.has(id):
			_next[id] = _clock + _rng.randf() / (rate * power)
			continue
		if _clock < float(_next[id]):
			continue
		_next[id] = _clock + maxf(APART_S, -log(maxf(_rng.randf(), 1e-4)) / (rate * power))
		var s := _stroke_in(data, k, _rng)
		var crowd := 0
		for other in _strokes:
			if _clock - float(other["born"]) < 1.0 and (other["at"] as Vector3).distance_to(s["at"]) < NEARBY:
				crowd += 1
		if crowd < 2 and _strokes.size() < STROKES:
			s["born"] = _clock
			_strokes.append(s)
	if _next.size() > ROWS * 2:
		_next.clear()


# A stroke somewhere the storm of row `k` can have one (storm_shape.gdshaderinc's fourth value is high there).
func _stroke_in(data: PackedFloat32Array, k: int, rng: RandomNumberGenerator) -> Dictionary:
	var kind := int(data[k + 4])
	var shape := data[k + 15]
	var p := Vector2.from_angle(rng.randf() * TAU) * sqrt(rng.randf()) * 0.55
	if kind == 0:
		p = Vector2.from_angle(rng.randf() * TAU) * (rng.randf_range(0.08, 0.15) if rng.randf() < 0.45 else rng.randf_range(0.28, 0.65))
	elif kind == 1:
		var y := rng.randf_range(-0.7, -0.02)
		p = Vector2(0.28 - (0.50 + 0.32 * shape) * y * y + rng.randf_range(-0.05, 0.05), y)
	elif kind == 2:
		# One of the towers (storm_thunder).
		var t := float(rng.randi_range(0, 4)) + shape * 37.0
		var a := _hash(t) * 6.2832
		var far := 0.12 + 0.44 * _hash(t + 11.0)
		var wide := 0.11 + 0.15 * _hash(t + 23.0)
		p = Vector2(far * cos(a) * 1.25, far * sin(a) * 0.8) + Vector2.from_angle(rng.randf() * TAU) * wide * 0.7 * rng.randf()
	var at := Vector3(data[k], data[k + 1], data[k + 2])
	var east := Vector3(at.z, 0.0, -at.x).normalized()
	var north := at.cross(east)
	var mirror := -1.0 if data[k + 5] * data[k + 6] < 0.0 else 1.0
	var off := east * p.x * mirror + north * p.y * data[k + 6]
	var angle := p.length() * data[k + 3]
	if off.length() > 1e-6:
		at = at * cos(angle) + off.normalized() * sin(angle)
	return {"at": at.normalized(), "born": _clock, "radius": rng.randf_range(0.0055, 0.011), "seed": rng.randf(),
		"peak": rng.randf_range(0.55, 1.1)}


static func _hash(n: float) -> float:
	var v := sin(n * 12.9898 + 4.137) * 43758.5453
	return v - floor(v)


# The strokes held for a picture: the same ones every time.
func _hold() -> Array[Dictionary]:
	if _held.is_empty():
		var rng := RandomNumberGenerator.new()
		rng.seed = 7
		for i in maxi(_count, 0):
			var k := i * STRIDE
			if _sent[k + 10] > 0.15 and _held.size() < STROKES - 1:
				_held.append(_stroke_in(_sent, k, rng))
				if _sent[k + 10] > 0.6:
					_held.append(_stroke_in(_sent, k, rng))
	return _held
