# Run headless with --script res://tests/audio_test.gd -- --check-audio.
# Capture the dummy mix without sending any sound to the device or writing settings.
extends SceneTree

var capture := AudioEffectCapture.new()
var failed := false


func _initialize() -> void:
	call_deferred("_run")


func _check(ok: bool, msg: String) -> void:
	print("ok  " if ok else "FAIL  ", msg)
	failed = failed or not ok


func _sample(seconds: float) -> Vector2:
	capture.clear_buffer()
	await create_timer(seconds).timeout
	var frames := capture.get_buffer(capture.get_frames_available())
	var peak := 0.0
	var energy := 0.0
	for frame in frames:
		peak = maxf(peak, maxf(absf(frame.x), absf(frame.y)))
		energy += frame.length_squared()
	var rms := sqrt(energy / maxf(1, frames.size() * 2))
	print(frames.size(), " frames  peak ", peak, "  rms ", rms)
	return Vector2(peak, rms)


# The rain's parts are all there and go round; harder rain is louder, only hard rain whistles, and what it
# falls on and the height it is heard from change which parts sound. Heard with everything else silent.
func _check_rain() -> void:
	var Rain = load("res://scripts/rain_sound.gd")   # not by its name: the game it knows is not up when this script is read
	var fields := [0.0, 1.0, 0.0, 0.0]
	var light: Dictionary = Rain.layers(0.0, 1.0, fields)
	var heavy: Dictionary = Rain.layers(1.0, 1.0, fields)
	_check(heavy.keys().all(func(part): return part in Rain.parts()), "every part the rain asks for has its loop")
	_check(light["wind"] == 0.0 and Rain.layers(0.45, 1.0, fields)["wind"] == 0.0 and heavy["wind"] == 1.0, "only hard rain brings the wind")
	_check(heavy["drops_fields_heavy"] > 0.0 and heavy["drops_roofs_heavy"] == 0.0, "the drops sound like what they fall on")
	var high: Dictionary = Rain.layers(1.0, 20.0, fields)
	_check(high["wash_heavy"] == 0.0 and high["drops_fields_heavy"] == 0.0 and high["far"] > 0.0, "from high up only the far roar is left")
	var game := root.get_node("Game")
	game.settings.music = 0
	game.settings.ambience = 0
	await create_timer(0.3).timeout
	var rain = Rain.new()
	root.add_child(rain)
	rain.fetch()
	for part in Rain.parts():
		_check(ResourceLoader.load_threaded_get(Rain.FOLDER + part + ".ogg") is AudioStreamOggVorbis, "rain part " + part)
		ResourceLoader.load_threaded_request(Rain.FOLDER + part + ".ogg")
	var last := 0.0
	for strength in [0.0, 0.45, 1.0]:
		rain.target = Rain.layers(strength, 1.0, fields)
		for i in 40:
			await process_frame
			rain.mix(0.1, 1.0)
		# The live mix starts each loop at random. Compare the same spread of
		# phases across the 19–53 s loops, leaving the seek out of the capture.
		var power := 0.0
		const WINDOWS := 6
		for i in WINDOWS:
			for player: AudioStreamPlayer in rain.get_children():
				if player.playing:
					player.seek(player.stream.get_length() * (i + 0.5) / WINDOWS)
			await create_timer(0.12).timeout
			var heard := await _sample(0.8)
			_check(heard.x > 0.02 and heard.x < 0.995, "rain at %.2f sounds without clipping in window %d" % [strength, i + 1])
			power += heard.y * heard.y
		var rms := sqrt(power / WINDOWS)
		print("rain %.2f combined RMS %.5f" % [strength, rms])
		_check(rms > last, "rain at strength %.2f is louder than lighter rain" % strength)
		last = rms
	_check(rain.get_children().all(func(p): return p.stream.loop), "and its parts go round")
	rain.quiet()
	for i in 60:
		rain.mix(0.1, 1.0)
	_check(rain.get_children().all(func(p): return not p.playing), "when the rain has gone it is silent")
	rain.target = light
	rain.mix(0.1, 1.0)
	rain.mix(0.1, 0.0)
	_check(rain.get_children().all(func(p): return not p.playing), "with the world's sounds off it is silent")
	rain.free()


func _check_calls() -> void:
	var game := root.get_node("Game")
	var sound = game.soundscape
	game.settings.ambience = 100
	sound.set_process(false)
	var beasts = load("res://scripts/legends/beast_view.gd")
	for kind in beasts.ORDER:
		var source := {"id": hash(kind), "kind": kind, "gain": 1.0, "pitch": 1.0}
		sound._listen_for_call(source)
		_check(not sound._call.playing, kind + " waits before calling")
		var paths: Array[String] = []
		for take in sound.CALL_SUFFIXES.size():
			sound._next_call = 0.0
			for i in 60:
				await process_frame
				sound._listen_for_call(source)
				if sound._call.playing:
					break
			var heard := await _sample(1.25)
			_check(sound._call.playing and not sound._call.stream.loop and heard.x > 0.02 and heard.x < 0.995, kind + " calls once without clipping")
			_check(sound.call_position(source.id) > 0.0 and sound.call_position(source.id + 1) == 0.0, kind + " animates only the caller")
			sound._call.stop()
			_check(sound.call_position(source.id) == 0.0, kind + " stops moving with the call")
			sound._listen_for_call(source)
			_check(not sound._call.playing, kind + " leaves quiet after a call")
			if sound._call.stream:
				var path: String = sound._call.stream.resource_path
				_check(not paths.has(path), kind + " plays a different recording each time")
				paths.append(path)
		_check(paths.size() == sound.CALL_SUFFIXES.size(), kind + " plays every call")
	sound.set_process(true)
	game.settings.ambience = 0


func _run() -> void:
	var game := root.get_node("Game")
	var sound = game.soundscape
	if not sound:
		print("Missing --check-audio")
		quit(1)
		return
	capture.buffer_length = 4.0
	AudioServer.add_bus_effect(0, capture)
	for p in sound._bed:
		_check(p.stream.loop_mode == AudioStreamWAV.LOOP_FORWARD, "looping bed " + p.stream.resource_path)
	await _check_rain()
	await _check_calls()
	game.settings.music = 0
	game.settings.ambience = 100
	var air := await _sample(0.85)
	_check(air.x > 0.0001 and air.x < 1.0, "wind reaches the master bus")
	game.settings.ambience = 0
	game.settings.music = 100
	var music := await _sample(2.35)
	_check(music.x > 0.02 and music.x < 0.995, "the score sounds without clipping")
	game.settings.music = 0
	await create_timer(0.32).timeout
	var muted := await _sample(0.30)
	_check(muted.x < 0.00001 and muted.y == 0, "both controls mute the mix")
	# Every piece of the score is there, its stems equally long, and sounds without clipping.
	game.settings.ambience = 0
	game.settings.music = 100
	for piece in ["mark", "field"] + sound.FILM + sound.BEFORE + sound.ROUNDS + sound._chapter_pieces() + sound.AGES + sound.ANSWERS:
		var deck = sound._start(piece)
		var rings: float = deck.streams.get_sync_stream(0).get_length()
		for i in deck.streams.stream_count:
			_check(absf(deck.streams.get_sync_stream(i).get_length() - rings) < 0.01, "%s, stem %d of %d: %.1f s" % [piece, i + 1, deck.streams.stream_count, rings])
		_check(rings > float(sound._lengths.get(piece, 1e9)), "%s rings on after its last bar" % piece)
		sound._decks.erase(deck)
		deck.player.volume_linear = 1.0
		deck.player.seek(rings * 0.55)
		var heard := await _sample(0.4)
		_check(heard.x > 0.02 and heard.x < 0.995, "%s sounds" % piece)
		deck.player.queue_free()
		await process_frame
	# A chapter that begins under the sea has a piece for it, and hands over where it comes out.
	var ashore := {"kind": 3}   # LifePassages.ASHORE, which cannot be named here either
	var on := func(): return sound._decks.filter(func(d): return d.target > 0.0).map(func(d): return d.piece)
	sound.life("way", ashore)
	_check(on.call() == ["life_deep"], "the way ashore begins in the sea")
	sound.life("ashore", ashore)
	_check(on.call() == ["life_shore"], "and the shore's piece takes over from it")
	sound.life("rest", ashore)
	_check(on.call() == ["life_shore"], "come to the rest too soon, it is the one that goes on")
	for chapter in sound.CHAPTERS:
		var its: Array = sound.CHAPTERS[chapter]
		_check(its[1] < float(sound._lengths[its[0]]), "%s is still playing when its chord comes" % its[0])
	# All of a struck stone is in its first instant, so it has to be up from the start, not from the next
	# frame on. Without a screen frames are too short to show the difference: at 30 a second they are not.
	Engine.max_fps = 30
	game.settings.music = 0
	game.settings.ambience = 100
	await create_timer(0.4).timeout
	var before := await _sample(0.3)
	var softest := 1.0
	for i in 5:
		sound.life("knap", {"kind": 6})
		softest = minf(softest, (await _sample(0.3)).x)
	_check(softest > before.x + 0.15, "the crack of every struck stone is heard")
	Engine.max_fps = 0
	AudioServer.remove_bus_effect(0, AudioServer.get_bus_effect_count(0) - 1)
	game.settings.music = 50
	game.settings.ambience = 50
	await create_timer(0.65).timeout
	if failed:
		sound.stop_all()
		await create_timer(0.2).timeout
		quit(1)
	else:
		print("PASS")
		game.quit_game()
