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
	print(frames.size(), " frames  peak ", peak, "  rms ", sqrt(energy / maxf(1, frames.size() * 2)))
	return Vector2(peak, energy)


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
