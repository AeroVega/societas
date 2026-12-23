# Original score for Societas. The instruments come from tools/compose.py.
# Music runs on wall time. The simulation supplies cues, never a metronome.
extends Node

const GUT := preload("res://assets/audio/gut.wav")
const REED := preload("res://assets/audio/reed.wav")
const CLAY := preload("res://assets/audio/clay.wav")
const BEDS := [preload("res://assets/audio/wind.wav"), preload("res://assets/audio/rain.wav"), preload("res://assets/audio/embers.wav")]
# The opening: a pad under the field of rocks, a swell before each great body, its blow, and the
# chord the planet is found in. formation_film.gd says when.
const NEBULA := preload("res://assets/audio/nebula.wav")
const SWELL := preload("res://assets/audio/swell.wav")
const IMPACT := preload("res://assets/audio/impact.wav")
const ARRIVAL := preload("res://assets/audio/arrival.wav")
const SWELL_S := 10.0 # from the swell's start to the blow it leads to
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
var _pad: AudioStreamPlayer       # the opening's pad, while its stage stands
var _pad_gain := 0.0
var _cues: Array[AudioStreamPlayer] = []   # the opening's single sounds; meta "gain", and "world_sound" for the blows
var _cut := 1.0                   # what is left of them after a skip
var _skipped := false


func _ready() -> void:
	for clip in BEDS:
		var p := _player()
		p.stream = clip
		_bed.append(p)
	for i in MAX_VOICES:
		_notes.append(_player())
	_pad = _player()
	_pad.stream = NEBULA
	for i in 5:
		_cues.append(_player())


func _player() -> AudioStreamPlayer:
	var p := AudioStreamPlayer.new()
	p.volume_db = -80
	add_child(p)
	return p


func stop_all() -> void:
	set_process(false)
	_phrase.clear()
	for p in _notes + _bed + _cues + [_pad]:
		p.stop()


func enter(world: Node) -> void:
	_world = world
	_planet = -1
	_last.clear()
	_next_read = 0
	_phrase.clear()
	_next_phrase = _time + 1.2


# A moment of the opening, from the title's dawn to the first look at the planet.
func opening(cue: String) -> void:
	match cue:
		"dawn":
			_next_phrase = _time + 2.4
		"gather":
			_skipped = false
			_cut = 1.0
			_phrase.clear()
			_play_cue(SWELL, 0.50, 1.0)
		"first":
			_play_cue(IMPACT, 0.42, 1.30, true)
			_play_cue(SWELL, 0.42, 1.0, false, SWELL_S - 5.4)
		"second":
			_play_cue(IMPACT, 0.66, 1.0, true)
		"fall":
			_play_cue(SWELL, 0.90, 1.0, false, SWELL_S - 4.8)
		"giant":
			_play_cue(IMPACT, 1.0, 0.70, true)
			_play_cue(IMPACT, 0.45, 1.12, true)
		"arrive":
			_play_cue(ARRIVAL, 0.80, 1.0)
			# The fire's call, long before there is a fire.
			_phrase.clear()
			for note in [[2.6, 50, 0.30], [3.7, 57, 0.28], [4.8, 62, 0.30], [6.6, 64, 0.20], [7.7, 69, 0.22]]:
				_queue(note[0], GUT, note[1], note[2])
			_queue(4.9, REED, 50, 0.16)
			_queue(7.8, CLAY, 81, 0.07)
			_next_phrase = _time + 26.0
		"skip":
			_skipped = true
			_phrase.clear()
		"end":
			if _skipped:
				_signal([50, 57, 62], GUT)


func _play_cue(sound: AudioStream, gain: float, pitch: float, world_sound := false, from := 0.0) -> void:
	for p in _cues:
		if not p.playing:
			p.stream = sound
			p.pitch_scale = pitch
			p.set_meta("gain", gain)
			p.set_meta("world_sound", world_sound)
			p.volume_linear = 0.00001
			p.play(from)
			return


func _mix_opening(delta: float, music: float, ambience: float) -> void:
	var on := 0.0
	if is_instance_valid(Game.stage):
		on = 0.62 if Game.forming() else 0.50
	_pad_gain = lerpf(_pad_gain, on, 1.0 - exp(-delta * (0.9 if on > 0.0 else 0.55)))
	if _pad_gain * music > 0.001:
		if not _pad.playing:
			_pad.play()
		_pad.volume_linear = _pad_gain * music
	elif _pad.playing:
		_pad.stop()
	_cut = move_toward(_cut, 0.0 if _skipped else 1.0, delta * 1.8)
	for p in _cues:
		if not p.playing:
			continue
		var level: float = p.get_meta("gain") * (ambience if p.get_meta("world_sound") else music) * _cut * _duck
		if _cut <= 0.0:
			p.stop()
		else:
			p.volume_linear = maxf(0.00001, level)
	if Game.forming():
		_next_phrase = maxf(_next_phrase, _time + 1.5)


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
	_mix_opening(delta, music, ambience)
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
	if is_instance_valid(Game.stage):
		_target[0] = 0.0 # no wind out there
		return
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
	var focus: Vector3 = _world.rig.target
	var radius := float(state.params.get("radius_km", 6371.0))
	var close := clampf(1.0 - float(_world.rig.dist) / 0.125, 0.0, 1.0) if region.close else 0.0
	_target[0] = 0.065 + 0.17 * close
	_hungry = bool(so.get("any_hungry", false))
	if close > 0.0:
		_target[2] = maxf(_target[2], float(_world.sim.soundscape_hearth_presence(focus, radius, bool(fire.active), int(fire.bearer))) * close)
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
