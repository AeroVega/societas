# The sound of rain: loops of its parts (tools/rain.py) laid over each other by how hard it rains where the
# camera looks, what it falls on there and how high the camera stands. Close by there is the wash and the
# drops on leaves, fields, water and roofs; from higher up, one soft roar. Hard rain brings a whistling wind.
# It follows the weather that is drawn (air_view.gd), so no rain is heard that is not seen. Soundscape owns it.
class_name RainSound
extends Node

const FOLDER := "res://assets/audio/rain/"
const STAGES := ["light", "steady", "heavy"]
const STRENGTHS := [0.0, 0.45, 1.0]             # of the stages (tools/rain.py STRENGTHS)
const SURFACES := ["leaves", "fields", "water", "roofs"]
const DROPS := 1.0 / 3.0                       # tools/rain.py DROPS_UP writes the drops that much louder
const LEVEL := 0.85                            # of all of it, under the score
const STORM := Vector2(0.10, 1.0)              # the drawn rain (AirView.mood.y) that is the lightest and the hardest heard
const WIND_FROM := 0.55                        # the strength at which the wind starts to whistle
const HIGH_KM := Vector2(3.0, 14.0)            # over these distances of the view the single drops are lost
const FAINT_KM := 26.0                         # and it is this faint by here, before the weather itself goes:
const FAINT := 0.45
const EASE := 1.8                              # as the other sounds of the world, a second
const HOMES_SHARE := 0.7                       # of a town's ground under roofs, to the ear
const FARMED_TOWNS := 10.0                     # a settlement's fields reach this many times as far as its homes,
const FARMED_KM := 3.0                         # and at least this far
# How much of the wild ground is under leaves, by biome.
const LEAFY := {4: 0.85, 8: 0.85, 9: 0.95, 11: 0.25, 12: 0.25, 13: 0.9, 14: 1.0}

var target := {}                               # part: how loud it should be
var _players := {}                             # part: its player, once it has sounded


static func parts() -> Array:
	var out := ["wind", "far"]
	for stage in STAGES:
		out.append("wash_" + stage)
		for face in SURFACES:
			out.append("drops_%s_%s" % [face, stage])
	return out


# Read beside the game, before the first rain needs them.
func fetch() -> void:
	for part in parts():
		if not _players.has(part):
			_players[part] = null
			ResourceLoader.load_threaded_request(FOLDER + part + ".ogg")


func quiet() -> void:
	target = {}


func listen(main: Node) -> void:
	var air: AirView = main.air
	var shown := air.mix_on * air.weather_on() * smoothstep(STORM.x * 0.4, STORM.x * 2.0, air.mood.y)
	if shown < 0.001:
		quiet()
		return
	var km := float(main.rig.dist) * float(main.state["params"]["radius_km"])
	target = layers(inverse_lerp(STORM.x, STORM.y, air.mood.y), km, ground(main, km))
	for part in target:
		target[part] *= shown * LEVEL


# How loud each part is for rain of this strength (0 to 1), seen from `km` away, over ground that is so
# much leaves, fields, water and roofs. The parts are noise, so shares are of their power, not their level.
static func layers(strength: float, km: float, faces: Array) -> Dictionary:
	strength = clampf(strength, 0.0, 1.0)
	var high := smoothstep(log(HIGH_KM.x), log(HIGH_KM.y), log(maxf(km, 0.01)))
	var faint := lerpf(1.0, FAINT, smoothstep(log(HIGH_KM.x), log(FAINT_KM), log(maxf(km, 0.01))))
	var near := sqrt(1.0 - high) * faint
	var wind := smoothstep(WIND_FROM, 1.0, strength)
	var out := {"wind": wind * faint * lerpf(1.0, 0.42, high), "far": sqrt(high) * faint * lerpf(0.35, 1.3, strength)}
	var from := 0 if strength < STRENGTHS[1] else 1
	var on := inverse_lerp(STRENGTHS[from], STRENGTHS[from + 1], strength)
	for i in STAGES.size():
		var share := near * sqrt(1.0 - on if i == from else on if i == from + 1 else 0.0)
		out["wash_" + STAGES[i]] = share
		for k in SURFACES.size():
			out["drops_%s_%s" % [SURFACES[k], STAGES[i]]] = share * sqrt(faces[k]) * DROPS
	return out


# What the rain falls on round the middle of the view: the shares of leaves, fields, water and roofs.
static func ground(main: Node, km: float) -> Array:
	var at: Vector3 = main.rig.target.normalized()
	var radius := float(main.state["params"]["radius_km"])
	var reach := clampf(km * 0.35, 0.05, 3.0)
	var info: Dictionary = main.sim.cell_info(main.sim.cell_at(at))
	var water := 0.0
	var height: float = main.sim.ground_height_m(at)
	var lake: Dictionary = main.sim.water_at(at)
	if height < float(main.state["params"].get("ocean_level_m", 0.0)) or height < float(lake.get("lake_m", -INF)):
		water = 1.0
	else:
		var river: Array = main.sim.river_nearest(at)
		if int(river[4]) >= 0:
			water = covered(float(river[0]) + float(river[3]), float(river[3]), reach)
	var roofs := 0.0
	var farmed := false
	for g in main.groups():
		var away := (main.society_view.village_sites.get(int(g["id"]), g["direction"]) as Vector3).normalized().distance_to(at) * radius
		var town := Travel.town_km(g)
		roofs = maxf(roofs, covered(away, town, reach) * minf(town / reach, 1.0) * HOMES_SHARE)
		farmed = farmed or away < maxf(town * FARMED_TOWNS, FARMED_KM)
	var leaves: float = LEAFY.get(int(info.get("biome", -1)), 0.05)
	if farmed:
		leaves = minf(leaves, 0.2)
	var land := 1.0 - water
	var open := land * (1.0 - roofs)
	return [open * leaves, open * (1.0 - leaves), water, land * roofs]


# How much of a stretch `reach` either side of here lies within `half` of a middle `away` from here.
static func covered(away: float, half: float, reach: float) -> float:
	return clampf((minf(away + half, reach) - maxf(away - half, -reach)) / (2.0 * reach), 0.0, 1.0)


# `room`: the player's volume for the world's sounds, and what else makes room.
func mix(delta: float, room: float) -> void:
	for part in _players:
		var gain := float(target.get(part, 0.0)) * room
		var p: AudioStreamPlayer = _players[part]
		if p == null:
			if gain < 0.001:
				continue
			p = _start(part)
			if p == null:
				continue
		var level := lerpf(p.volume_linear, gain, 1.0 - exp(-delta * EASE))
		if room <= 0.0 or (gain < 0.001 and level < 0.001):
			if p.playing:
				p.stop()
			p.volume_linear = 0.00001
			continue
		if not p.playing:
			p.play(randf() * p.stream.get_length())      # never the same stretch at the same time
		p.volume_linear = maxf(level, 0.00001)


func _start(part: String) -> AudioStreamPlayer:
	if ResourceLoader.load_threaded_get_status(FOLDER + part + ".ogg") != ResourceLoader.THREAD_LOAD_LOADED:
		return null
	var p := AudioStreamPlayer.new()
	p.stream = ResourceLoader.load_threaded_get(FOLDER + part + ".ogg")
	(p.stream as AudioStreamOggVorbis).loop = true
	p.volume_linear = 0.00001
	add_child(p)
	_players[part] = p
	return p


func stop() -> void:
	quiet()
	for p in _players.values():
		if p != null:
			p.stop()
