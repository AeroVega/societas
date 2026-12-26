# Original score for Societas. The pieces are written and played by tools/score.py, the single
# instruments and the sounds of the world by tools/compose.py, the rain (rain_sound.gd) by tools/rain.py.
# Music runs on wall time. The simulation supplies cues, never a metronome.
#
# A piece is three stems that sound together (ground, hands, voice), so the world can thin or fill
# it without breaking it. Between pieces there is quiet, and one of the old plucked lines alone.
extends Node

const CALL_SUFFIXES := ["", "_2", "_3", "_4"]
const GUT := preload("res://assets/audio/gut.wav")
const REED := preload("res://assets/audio/reed.wav")
const CLAY := preload("res://assets/audio/clay.wav")
const BEDS := [preload("res://assets/audio/wind.wav"), preload("res://assets/audio/embers.wav"),
	preload("res://assets/audio/surf.wav"), preload("res://assets/audio/under.wav")]
# The opening: a pad under the field of rocks, a swell before each great body and its blow.
# formation_film.gd says when.
const NEBULA := preload("res://assets/audio/nebula.wav")
const SWELL := preload("res://assets/audio/swell.wav")
const IMPACT := preload("res://assets/audio/impact.wav")
# The ages of life: through the sea's surface, what sweeps over the picture, and the first stone struck.
const PLUNGE := preload("res://assets/audio/plunge.wav")
const SWEEP := preload("res://assets/audio/sweep.wav")
const KNAP := preload("res://assets/audio/knap.wav")
const SCORE := "res://assets/audio/score/"
const STEMS := ["ground", "hands", "voice"]
const FILM := ["film_gather", "film_first", "film_fall", "film_giant", "film_reveal", "film_home"]
const ANSWERS := ["answer_good", "answer_bad"]
# What the world is heard with: a planet before life, and the ages after the first fire.
const BEFORE := ["before_life", "deep_water"]
const AGES := ["hearth", "long_walk", "deep_water", "long_night"]
const HARD := "long_night"      # when people go hungry
# The ages between them (scripts/life). Each chapter has a piece that begins with its low flight
# and has its great chord so many seconds on, where the chapter's name comes: written to
# life_passages.gd's times (tools/score.py the_ages). A third name is a piece of its own for the way
# there, until the cue "ashore". The flights round the planet take turns.
const CHAPTERS := {0: ["life_world", 0.0], 1: ["life_sea", 8.6], 2: ["life_air", 32.5], 3: ["life_shore", 10.0, "life_deep"],
	4: ["life_roots", 25.0], 5: ["life_hard", 14.6], 6: ["life_home", 40.95]}
const ROUNDS := ["life_race", "life_rise"]
const RESTS := [17.0, 24.0, 20.0, 31.0]  # seconds of quiet after a piece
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
var _rain := RainSound.new()
var _call: AudioStreamPlayer
var _calls := {}                   # path -> one shot, null while it loads
var _call_index := {}              # kind -> which recording to play next
var _caller := 0
var _next_call := 0.0
var _call_gain := 0.0
var _pitch_gain := {}
var _target := [0.0, 0.0, 0.0, 0.0]
var _phrase := []
var _time := 0.0
var _next_phrase := 0.0
var _next_read := 0.0
var _theme := 0
var _last := {}
var _planet := -1
var _decks: Array[Deck] = []      # the pieces sounding now
var _lengths := {}                # piece: seconds to its last bar, without what rings on
var _sheets := {}                 # piece: its stream or streams, once loaded
var _next_piece := 0.0
var _played := ""                 # the last piece of the world's
var _turn := 0
var _answering := 0.0             # until when the pieces make room for a signal
var _living := false              # Part Two: there are people
var _near := 0.0                  # how close the player looks, 0 to 1
var _choosing := false            # on the new-game page
var _hungry := false
var _duck := 1.0
var _answered := 1.0
var _pad: AudioStreamPlayer       # the opening's pad, while its stage stands
var _pad_gain := 0.0
var _cues: Array[AudioStreamPlayer] = []   # the opening's single sounds; meta "gain", and "world_sound" for the blows
var _cut := 1.0                   # what is left of them after a skip
var _skipped := false
var _grown := 0.0                 # how far the ages have come, 0 to 1: the flights gain their voice by it


# One piece sounding: its player, how loud it is and where that is going.
class Deck:
	var piece: String
	var player: AudioStreamPlayer
	var streams: AudioStreamSynchronized
	var level := 1.0
	var target := 1.0
	var rate := 1.0           # change of level a second
	var began := 0.0
	var follows := false      # its end has been seen to
	var hushed := false       # its voice goes first, so that the next one's is heard alone
	var weights := [1.0, 1.0, 1.0]


func _ready() -> void:
	# With everything turned up, a great blow over the full score is held just under full scale.
	var ceiling := AudioEffectHardLimiter.new()
	ceiling.ceiling_db = -0.5
	AudioServer.add_bus_effect(0, ceiling)
	var known = JSON.parse_string(FileAccess.get_file_as_string(SCORE + "lengths.json"))
	if known is Dictionary:
		_lengths = known
	for piece in ["mark", "field"] + FILM:
		_fetch(piece)
	for clip in BEDS:
		var p := _player()
		p.stream = clip
		_bed.append(p)
	add_child(_rain)
	_call = _player()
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
	for p in _notes + _bed + _cues + [_pad, _call]:
		p.stop()
	for deck in _decks:
		deck.player.stop()
	_rain.stop()


func enter(world: Node) -> void:
	_call.stop()
	_caller = 0
	_call_gain = 0.0
	_world = world
	_planet = -1
	_last.clear()
	_next_read = 0
	_phrase.clear()
	_next_phrase = _time + 1.2
	if world != null:
		for piece in BEFORE + AGES + ANSWERS:
			_fetch(piece)
		_rain.fetch()
		_next_piece = _time + 2.0
	else:
		_next_piece = _time + 0.6


# --- The pieces -------------------------------------------------------------------------

func _files(piece: String) -> Array:
	return [SCORE + piece + ".ogg"] if piece == "mark" or piece in FILM or piece in ANSWERS or piece in _chapter_pieces() \
			else STEMS.map(func(stem): return SCORE + piece + "_" + stem + ".ogg")


func _chapter_pieces() -> Array:
	return CHAPTERS.values().map(func(c): return c[0]) + CHAPTERS.values().filter(func(c): return c.size() > 2).map(func(c): return c[2])


# Read beside the game, so that starting a piece never stops a frame.
func _fetch(piece: String) -> void:
	if not _sheets.has(piece):
		_sheets[piece] = null
		for file in _files(piece):
			ResourceLoader.load_threaded_request(file)


func _start(piece: String, from := 0.0) -> Deck:
	_fetch(piece)
	if _sheets[piece] == null:
		_sheets[piece] = _files(piece).map(func(file): return ResourceLoader.load_threaded_get(file))
	var deck := Deck.new()
	deck.piece = piece
	deck.began = _time - from
	deck.streams = AudioStreamSynchronized.new()
	deck.streams.stream_count = _sheets[piece].size()
	for i in _sheets[piece].size():
		deck.streams.set_sync_stream(i, _sheets[piece][i])
	if _sheets[piece].size() > 1:
		deck.weights = _balance(piece)
	_weigh(deck)
	deck.player = _player()
	deck.player.stream = deck.streams
	deck.player.volume_linear = _room_for(deck) * float(Game.settings.music) / 100.0
	deck.player.play(from)
	_decks.append(deck)
	return deck


func _fade(seconds: float, but := "") -> void:
	for deck in _decks:
		if deck.piece != but:
			deck.target = 0.0
			deck.rate = 1.0 / maxf(seconds, 0.05)
			deck.follows = true


func _sounding(piece: String) -> bool:
	return _decks.any(func(d): return d.piece == piece and d.target > 0.0)


# How much of each stem the moment asks for.
func _balance(piece: String) -> Array:
	if piece in ROUNDS:
		return [1.0, lerpf(0.55, 1.0, _grown), lerpf(0.0, 1.0, _grown)]
	if is_instance_valid(Game.stage):
		return [0.9, 0.85, 0.30] if _choosing else [1.0, 1.0, 1.0]
	if _hungry:
		return [1.0, 0.35, 0.90]
	return [1.0, lerpf(0.72, 1.0, _near) if _living else 0.85, 1.0]


func _weigh(deck: Deck) -> void:
	for i in deck.streams.stream_count:
		deck.streams.set_sync_stream_volume(i, linear_to_db(maxf(deck.weights[i], 0.0001)))


func _room_for(deck: Deck) -> float:
	return maxf(deck.level * _duck * (_answered if not deck.piece in ANSWERS else 1.0), 0.00001)


func _mix_pieces(delta: float, music: float) -> void:
	_answered = move_toward(_answered, 0.40 if _time < _answering else 1.0, delta * (1.6 if _time < _answering else 0.35))
	var stage := is_instance_valid(Game.stage)
	for deck: Deck in _decks.duplicate():
		# A piece ends with the place it belongs to.
		var over: bool = not stage if deck.piece in ["mark", "field"] else stage and not Game.forming()
		if over and deck.target > 0.0:
			deck.target = 0.0
			deck.rate = 0.45
			deck.follows = true
		deck.level = move_toward(deck.level, deck.target, deck.rate * delta)
		if not deck.player.playing or deck.level <= 0.0 or music <= 0.0:
			deck.player.stop()
			deck.player.queue_free()
			_decks.erase(deck)
			continue
		deck.player.volume_linear = _room_for(deck) * music
		if deck.streams.stream_count > 1:
			var asked := _balance(deck.piece)
			for i in 3:
				var mute: bool = deck.hushed and i == 2
				deck.weights[i] = lerpf(deck.weights[i], 0.0 if mute else asked[i], 1.0 - exp(-delta * (6.0 if mute else 0.8)))
			_weigh(deck)
		if not deck.follows and _time - deck.began >= float(_lengths.get(deck.piece, 1e9)):
			deck.follows = true
			if deck.piece == "field":
				_start("field")   # its last bar leads to its first, and rings on over it
			elif deck.piece in ROUNDS:
				_start(deck.piece)    # still on the way round: again
			elif deck.piece in BEFORE or deck.piece in AGES or deck.piece in _chapter_pieces():
				var rest: float = RESTS[_turn % RESTS.size()]
				_next_piece = _time + rest
				_next_phrase = _time + rest * 0.38
	if music <= 0.0 or Game.forming():
		return
	if stage:
		if _time >= _next_piece and not _sounding("field") and not _sounding("mark"):
			_start("field")
	elif is_instance_valid(_world) and _time >= _next_piece:
		_next_piece = INF
		_start(_choose())


# The next of the world's pieces: never the last one again.
func _choose() -> String:
	var from: Array = AGES if _living else BEFORE
	_turn += 1
	var piece: String = HARD if _living and _hungry and _played != HARD else from[_turn % from.size()]
	if piece == _played:
		_turn += 1
		piece = from[_turn % from.size()]
	_played = piece
	return piece


# What is on the screen in the ages of life (scripts/life). "begin": the world is handed over;
# "round": up, and round the planet; "way": a chapter's low flight begins; "rest": time stands
# still there, however it was come to; "leave": the view is the player's again.
func life(cue: String, chapter: Dictionary) -> void:
	var music := float(Game.settings.music) > 0.0
	var its: Array = CHAPTERS.get(int(chapter.get("kind", -1)), [])
	match cue:
		"begin":
			_skipped = false
			_cut = 1.0
			for piece in ROUNDS + _chapter_pieces():
				_fetch(piece)
			_quiet(3.0)
		"round":
			var i := maxi(int(chapter.get("kind", 0)), 0)
			_grown = clampf(i / 4.0, 0.0, 1.0)
			_quiet(1.6)
			_play_cue(SWELL, 0.16, 1.5, false, SWELL_S - 4.6)
			if music:
				_start(ROUNDS[(i + 1) % 2])
		"way":
			for deck in _decks:
				deck.hushed = true
			_quiet(1.3)
			if music and not its.is_empty():
				_start(its[2] if its.size() > 2 else its[0])
		"ashore":      # out of the sea: the shore's piece takes over
			_quiet(1.2)
			if music:
				_start(its[0])
		"rest":
			# Come to sooner than its music would have it: that goes on from the great chord.
			if its.is_empty():
				return
			var late := func(d): return d.piece == its[0] and d.target > 0.0 and _time - d.began > float(its[1]) - 4.0
			if not _decks.any(late):
				_quiet(0.8)
				if music:
					_start(its[0], maxf(float(its[1]) - 0.05, 0.0))
		"leave":
			for deck in _decks:
				if deck.piece in ROUNDS:
					_quiet(1.2)
			if _next_piece == INF:
				_next_piece = _time + 20.0
		"plunge":
			_skipped = false
			_cut = 1.0
			_play_cue(PLUNGE, 0.62, 1.0, true)
		"surface":
			_skipped = false
			_cut = 1.0
			_play_cue(PLUNGE, 0.34, 1.35, true)
		"sweep":
			_skipped = false
			_cut = 1.0
			_play_cue(SWEEP, 0.42, randf_range(0.92, 1.06), true)
		"knap":
			_skipped = false
			_cut = 1.0
			_play_cue(KNAP, 0.40, randf_range(0.94, 1.06), true, 0.0, true)


# What sounds makes way for what comes; nothing else begins by itself.
func _quiet(seconds: float) -> void:
	_phrase.clear()
	_fade(seconds)
	_next_phrase = INF
	_next_piece = INF


# A moment of the opening, from the title's first frame to the first look at the planet.
func opening(cue: String) -> void:
	var music := float(Game.settings.music) > 0.0
	match cue:
		"mark":
			_phrase.clear()
			_next_phrase = INF
			_next_piece = _time + 1.0
			if music:
				_start("mark")
		"dawn":
			_next_phrase = INF
			if music and not _sounding("field"):
				_start("field")
		"passed":     # the splash was cut short
			_fade(0.9)
			opening("dawn")
		"gather":
			_skipped = false
			_cut = 1.0
			_phrase.clear()
			_fade(2.4)
			_play_cue(SWELL, 0.30, 1.0)
		"first":
			_play_cue(IMPACT, 0.42, 1.30, true)
			_play_cue(SWELL, 0.26, 1.0, false, SWELL_S - 5.4)
		"second":
			_play_cue(IMPACT, 0.66, 1.0, true)
		"fall":
			_play_cue(SWELL, 0.55, 1.0, false, SWELL_S - 4.8)
		"giant":
			_play_cue(IMPACT, 1.0, 0.70, true)
			_play_cue(IMPACT, 0.45, 1.12, true)
		"skip":
			_skipped = true
			_phrase.clear()
			_fade(0.6)
		"end":        # watched or not, the planet is met with the same chord and the fire's call
			if music:
				_start("film_home")
			_next_piece = _time + 27.0
			_next_phrase = INF
	if music and "film_" + cue in FILM:
		_start("film_" + cue)


# "struck": heard from its first instant. The others come up over a frame, which would swallow the
# crack of a stone: all of it is in the first 15 ms.
func _play_cue(sound: AudioStream, gain: float, pitch: float, world_sound := false, from := 0.0, struck := false) -> void:
	for p in _cues:
		if not p.playing:
			p.stream = sound
			p.pitch_scale = pitch
			p.set_meta("gain", gain)
			p.set_meta("world_sound", world_sound)
			p.volume_linear = maxf(0.00001, gain * float(Game.settings.ambience if world_sound else Game.settings.music) / 100.0 * _cut * _duck) if struck else 0.00001
			p.play(from)
			return


func _mix_opening(delta: float, music: float, ambience: float) -> void:
	var on := 0.0
	if is_instance_valid(Game.stage):
		on = 0.34 if Game.forming() else 0.20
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
	var held: bool = is_instance_valid(_world) and _world.journey.playing and _world.journey.paused
	_duck = move_toward(_duck, 0.42 if menu or held else 1.0, delta * 2.4)
	_mix_opening(delta, music, ambience)
	_mix_pieces(delta, music)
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
	_rain.mix(delta, ambience * _duck)
	if _call.playing:
		var level := lerpf(_call.volume_linear, _call_gain * ambience * _duck, 1.0 - exp(-delta * 9.0))
		if ambience <= 0.0 or (_call_gain == 0.0 and level < 0.001):
			_call.stop()
		else:
			_call.volume_linear = level
	if music <= 0:
		_phrase.clear()
		_next_phrase = _time + 0.35
		_next_piece = _time + 0.35
		for p in _notes:
			if p.playing:
				p.stop()
		return
	for p in _notes:
		if p.playing:
			p.volume_linear = _pitch_gain[p] * music * _duck
	if _time >= _next_phrase:
		if is_instance_valid(Game.stage) or not _decks.is_empty():
			_next_phrase = INF   # a piece sets the time of the line that follows it
		else:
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


# Something has happened: its few notes, with a chord under them when it is good news or bad, and
# whatever piece is playing makes room.
func _signal(notes: Array, tone: AudioStream = CLAY, chord := "") -> void:
	_phrase.clear()
	for i in notes.size():
		if notes[i] != REST:
			_queue(i * 0.38, tone, notes[i], 0.34)
	_queue(notes.size() * 0.38, REED, notes.back() - 12, 0.22)
	_answering = _time + notes.size() * 0.38 + 2.2
	if chord != "" and float(Game.settings.music) > 0.0 and not _sounding(chord):
		_start(chord)
	_next_piece = maxf(_next_piece, _time + 6)
	if _next_phrase != INF:
		_next_phrase = maxf(_next_phrase, _time + 12)


# Seconds into the recording, including any pitch change for the size of this animal.
func call_position(id: int) -> float:
	return _call.get_playback_position() if id == _caller and _call.playing else 0.0


# A moment to settle before the first call, then long irregular silences. As with rain, a pause
# to look around still lets the player listen. Nothing here advances the animal's own clock.
func _listen_for_call(source: Dictionary) -> void:
	if source.is_empty() or Game.settings.ambience <= 0:
		return
	var kind: String = source.kind
	if not _call_index.has(kind):
		_call_index[kind] = randi_range(0, CALL_SUFFIXES.size() - 1)
	var suffix: String = CALL_SUFFIXES[_call_index[kind]]
	var path := "res://assets/audio/legends/%s%s.ogg" % [kind, suffix]
	if not _calls.has(path):
		_calls[path] = null
		ResourceLoader.load_threaded_request(path)
	if _caller != source.id:
		if _call.playing:
			return
		_caller = source.id
		_next_call = _time + randf_range(1.6, 3.8)
	_call_gain = 0.80 * source.gain
	if _time < _next_call or _call.playing:
		return
	if _calls[path] == null:
		if ResourceLoader.load_threaded_get_status(path) != ResourceLoader.THREAD_LOAD_LOADED:
			return
		_calls[path] = ResourceLoader.load_threaded_get(path)
	_call.stream = _calls[path]
	_call.pitch_scale = source.pitch * randf_range(0.95, 1.04)
	_call.volume_linear = _call_gain * float(Game.settings.ambience) / 100.0 * _duck
	_call.play()
	_call_index[kind] = (_call_index[kind] + 1) % CALL_SUFFIXES.size()
	_next_call = _time + randf_range(42.0, 86.0)


func _listen() -> void:
	_target = [0.055, 0.0, 0.0, 0.0]
	_rain.quiet()
	_call_gain = 0.0
	_hungry = false
	_near = 0.0
	if is_instance_valid(Game.stage):
		var page := get_tree().current_scene
		_choosing = page != null and page.scene_file_path == Game.NEW_GAME_SCENE
		_target[0] = 0.0 # no wind out there
		return
	if not is_instance_valid(_world):
		return
	var state: Dictionary = _world.state
	if state.get("busy", true) or not state.get("has_planet", false):
		return
	if _world.journey.playing:
		_target = _world.journey.sounds()
		return
	if _planet != state.planet_serial:
		_planet = state.planet_serial
		_last.clear()
	var so: Dictionary = state.get("society", {})
	_living = state.get("locked", false) and so.has("flame")
	if not _living:
		_target[0] = 0.085
		_last = {"before": true}
		return
	var region = _world.region_view
	if _world.beast_view and not _world.pause_menu.visible:
		_listen_for_call(_world.beast_view.call_near())
	var fire: Dictionary = so.flame
	var focus: Vector3 = _world.rig.target
	var radius := float(state.params.get("radius_km", 6371.0))
	var close := clampf(1.0 - float(_world.rig.dist) / 0.125, 0.0, 1.0) if region.close else 0.0
	_target[0] = 0.065 + 0.17 * close
	_hungry = bool(so.get("any_hungry", false))
	_near = close
	if close > 0.0:
		_target[1] = maxf(_target[1], float(_world.sim.soundscape_hearth_presence(focus, radius, bool(fire.active), int(fire.bearer))) * close)
	_rain.listen(_world)
	var now := {"acumen": so.acumen, "third": fire.get("outcome", -1), "gift": so.bowl.get("record", -1), "bearer": fire.bearer, "origin": fire.origin,
		"homes": fire.branches, "verdict": fire.verdict, "rain": so.last_weather,
		"promise": so.promises.current, "finished": so.promises.elapsed == so.promises.duration}
	if _last.is_empty() or _last.has("before"):
		if now.gift >= 0:
			_signal([62, 57, 50, 55], GUT, "answer_good")
		elif fire.active:
			_signal([50, 57, 62], GUT, "answer_good")
		else:
			_signal([50, 57, 64, 69], REED)
	elif now.acumen < _last.acumen:
		_signal([50, 62, 69, 74], REED)
	elif _last.gift != now.gift and now.gift >= 0:
		_signal([62, 57, 50, 55], GUT, "answer_good")
	elif now.verdict >= 0 and _last.verdict != now.verdict:
		_signal([50, 57, 62, 69] if fire.fed >= fire.goal else [62, 57, 53, 50], CLAY, "answer_good" if fire.fed >= fire.goal else "answer_bad")
	elif now.third >= 0 and _last.third != now.third:
		_signal([50, 57, 62, 64, 69] if fire.score > fire.forecast else [62, REST, 57, 50], REED, "answer_good" if fire.score > fire.forecast else "answer_bad")
	elif now.origin != _last.origin or now.bearer != _last.bearer:
		_signal([50, 57, 62], GUT)
	elif _last.homes != now.homes:
		_signal([57, 62, 69, 74], GUT, "answer_good")
	elif _last.rain != now.rain:
		_signal([74, 69, 64, 62] if so.events.is_empty() or so.events[-1].rain_mm <= 0 else [62, 64, 69, 74])
	elif _last.promise != now.promise or _last.finished != now.finished:
		_signal([55, 62, 67])
	_last = now
