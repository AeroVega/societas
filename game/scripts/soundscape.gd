# Original score for Societas. The instruments come from tools/compose.py.
# Music runs on wall time. The simulation supplies cues, never a metronome.
extends Node

const GUT := preload("res://assets/audio/gut.wav")
const REED := preload("res://assets/audio/reed.wav")
const CLAY := preload("res://assets/audio/clay.wav")
const BEDS := [preload("res://assets/audio/wind.wav"), preload("res://assets/audio/rain.wav"), preload("res://assets/audio/embers.wav")]
const ROOT := 62.0 # D4
const MAX_VOICES := 10
const REST := -1
# The first three notes belong to the fire. A returning gift plays them
# backwards, resolving a fifth lower. A hungry season leaves space.
const LINES := [
	[50, 57, 62, REST, 64, 69, 67, REST, 62, REST, 57],
	[45, REST, 52, 57, 60, 64, REST, 62, 57, REST, 52],
	[43, 50, REST, 55, 57, REST, 62, 69, REST, 67, 62],
	[48, REST, 55, 60, REST, 62, 64, REST, 57, 55, 50],
]
var _world: Node
var _bed: Array[AudioStreamPlayer] = []
var _notes: Array[AudioStreamPlayer] = []
var _pitch_gain := {}
var _target := [0.0, 0.0, 0.0]
var _phrase := []
var _time := 0.0
var _next_phrase := 0.0
var _next_read := 0.0
var _theme := 0
var _last := {}
var _planet := -1
var _hungry := false
var _duck := 1.0


func _ready() -> void:
	for clip in BEDS:
		var p := _player()
		p.stream = clip
		_bed.append(p)
	for i in MAX_VOICES:
		_notes.append(_player())


func _player() -> AudioStreamPlayer:
	var p := AudioStreamPlayer.new()
	p.volume_db = -80
	add_child(p)
	return p


func stop_all() -> void:
	set_process(false)
	_phrase.clear()
	for p in _notes + _bed:
		p.stop()


func enter(world: Node) -> void:
	_world = world
	_planet = -1
	_last.clear()
	_next_read = 0
	_phrase.clear()
	_next_phrase = _time + 1.2


func _process(delta: float) -> void:
	_time += minf(delta, 0.20)
	if not is_instance_valid(_world) and _planet != -2:
		enter(null)
		_planet = -2
	if _time >= _next_read:
		_next_read = _time + 0.16
		_listen()
	var music := float(Game.settings.music) / 100.0
	var ambience := float(Game.settings.ambience) / 100.0
	var menu: bool = is_instance_valid(_world) and _world.pause_menu.visible
	_duck = move_toward(_duck, 0.42 if menu else 1.0, delta * 2.4)
	for i in _bed.size():
		var p := _bed[i]
		var gain := float(_target[i]) * ambience * _duck
		if gain > 0.0001 and not p.playing:
			p.play()
		var level := lerpf(p.volume_linear, gain, 1.0 - exp(-delta * 1.8))
		if ambience <= 0 or level < 0.0001 and gain <= 0.0001:
			if p.playing:
				p.stop()
				p.volume_db = -80
		else:
			p.volume_linear = maxf(0.00001, level)
	if music <= 0:
		_phrase.clear()
		_next_phrase = _time + 0.35
		for p in _notes:
			if p.playing:
				p.stop()
		return
	for p in _notes:
		if p.playing:
			p.volume_linear = _pitch_gain[p] * music * _duck
	if _time >= _next_phrase:
		_landscape()
	while not _phrase.is_empty() and _phrase.front()[0] <= _time:
		var event: Array = _phrase.pop_front()
		for player in _notes:
			if player.playing:
				continue
			player.stream = event[1]
			player.pitch_scale = pow(2.0, (event[2] - ROOT) / 12.0)
			_pitch_gain[player] = event[3]
			player.volume_linear = event[3] * music * _duck
			player.play()
			break


func _landscape() -> void:
	var melody: Array = LINES[_theme % LINES.size()]
	var beat := 0.76 if _hungry else 0.65
	var phrase := _theme
	_theme += 1
	for i in melody.size():
		var pitch: int = melody[i]
		if pitch == REST or (_hungry and i % 3 == 1):
			continue
		_queue(i * beat, GUT, pitch, 0.35 if i == 0 else 0.24)
		if i == 0 or i == 6:
			_queue(i * beat + 0.11, REED, pitch - (12 if i == 6 else 0), 0.22)
		if i == 4 or i == 9:
			_queue(i * beat + 0.32, CLAY, pitch + 12, 0.12)
	_next_phrase = _time + [26.5, 33.0, 24.0, 41.0][phrase % 4] + (9 if _hungry else 0)


func _queue(offset: float, sample: AudioStream, pitch: int, gain: float) -> void:
	_phrase.append([_time + offset, sample, pitch, gain])


func _signal(notes: Array, tone: AudioStream = CLAY) -> void:
	_phrase.clear()
	for i in notes.size():
		if notes[i] != REST:
			_queue(i * 0.38, tone, notes[i], 0.30)
	_queue(notes.size() * 0.38, REED, notes.back() - 12, 0.20)
	_next_phrase = _time + 12


func _listen() -> void:
	_target = [0.055, 0.0, 0.0]
	_hungry = false
	if not is_instance_valid(_world):
		return
	var state: Dictionary = _world.state
	if state.get("busy", true) or not state.get("has_planet", false):
		return
	if _planet != state.planet_serial:
		_planet = state.planet_serial
		_last.clear()
	var so: Dictionary = state.get("society", {})
	if not state.get("locked", false) or not so.has("flame"):
		_target[0] = 0.085
		_last = {"before": true}
		return
	var region = _world.region_view
	var fire: Dictionary = so.flame
	var focus: Vector3 = region.target
	var radius := float(state.params.get("radius_km", 6371.0))
	var close := clampf(1.0 - float(region.dist) / 0.125, 0.0, 1.0) if region.active else 0.0
	_target[0] = 0.065 + 0.17 * close
	for g in so.groups:
		_hungry = _hungry or g.hunger > 0.1
		if close == 0.0:
			continue
		var keeper: bool = fire.active and g.id == fire.bearer
		if keeper or g.hearth:
			var km := focus.angle_to(g.direction) * radius
			var presence := exp(-km / (65.0 if keeper else 20.0))
			_target[2] = maxf(_target[2], presence * close * (0.72 if keeper else 0.32))
	for e in so.events:
		if e.rain_mm > 0:
			var fraction := focus.angle_to(e.direction) * radius / maxf(e.radius_km, 1.0)
			_target[1] = maxf(_target[1], close * e.clouds * 0.66 * clampf(1.2 - fraction, 0, 1))
	var now := {"acumen": so.acumen, "third": fire.get("outcome", -1), "gift": so.bowl.get("record", -1), "bearer": fire.bearer, "origin": fire.origin,
		"homes": fire.branches, "verdict": fire.verdict, "rain": so.last_weather,
		"promise": so.promises.current, "finished": so.promises.elapsed == so.promises.duration}
	if _last.is_empty() or _last.has("before"):
		if now.gift >= 0:
			_signal([62, 57, 50, 55], GUT)
		elif fire.active:
			_signal([50, 57, 62], GUT)
		else:
			_signal([50, 57, 64, 69], REED)
	elif now.acumen < _last.acumen:
		_signal([50, 62, 69, 74], REED)
	elif _last.gift != now.gift and now.gift >= 0:
		_signal([62, 57, 50, 55], GUT)
	elif now.verdict >= 0 and _last.verdict != now.verdict:
		_signal([50, 57, 62, 69] if fire.fed >= fire.goal else [62, 57, 53, 50])
	elif now.third >= 0 and _last.third != now.third:
		_signal([50, 57, 62, 64, 69] if fire.score > fire.forecast else [62, REST, 57, 50], REED)
	elif now.origin != _last.origin or now.bearer != _last.bearer:
		_signal([50, 57, 62], GUT)
	elif _last.homes != now.homes:
		_signal([57, 62, 69, 74], GUT)
	elif _last.rain != now.rain:
		_signal([74, 69, 64, 62] if so.events.is_empty() or so.events[-1].rain_mm <= 0 else [62, 64, 69, 74])
	elif _last.promise != now.promise or _last.finished != now.finished:
		_signal([55, 62, 67])
	_last = now
