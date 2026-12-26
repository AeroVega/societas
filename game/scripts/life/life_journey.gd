# The age of life (docs/age-of-life.md): the journey through the ages between the world the player
# made and the first people, flown over that world itself.
#
# The simulation holds the ages (sim/ages.h): its chapters, the stage the world stands at, what the
# player changed. This directs what is seen of them. It asks for the next chapter as the camera
# leaves the last (`advance_age`, which moves a stage once however often it is asked), circles the
# planet until the world has arrived there, and flies down to where it happened. Time never runs
# ahead of the simulation's: the age shown is only ever between two chapters that both exist.
#
# At a chapter time stops. The player watches and goes on, or shapes the world with the tools of
# worldbuilding (state "journey.tools") for as long as they like. A chapter seen can be seen again:
# that is only a flight (`replay`), and asks the simulation for nothing.
class_name LifeJourney
extends Node

signal finished          # the first people are met: their name and the choice of a mode come next

enum { IDLE, WAITING, ROUND, DOWN, REST, SHAPE, ASK }

const FASTER := 3.0
const DIP := 0.45            # seconds to dark, and back (a skip; reduced motion)
const STILL_S := 7.0         # with less motion: how long a close view is looked at that the passage leaves behind
const GROWN_MS := 4500       # the longest the dark waits for what grows on the land it opens on
const RIVERS_MS := 8000        # the longest it circles for the rivers of the next chapter alone
const LEAD := 0.86           # how much of the time between two chapters passes going round the planet
const AHEAD_S := [0.5, 1.2, 2.2, 3.4, 5.0]   # how far ahead the land is built (seconds of the flight)
const RUSH := 14.0           # how much faster the weather goes by while it circles the planet
const HOLD := 0.8            # the place itself is seen again this long before the camera lifts from it
const LAND_SEEN := 0.15      # how close the land is left when the tools come out (globe radii)
# The page of the toolbox each chapter opens on.
const FIRST_PAGE := {LifePassages.FIRST_LIFE: "water", LifePassages.OXYGEN: "climate", LifePassages.ASHORE: "water",
	LifePassages.ROOTS: "riches", LifePassages.PRESSURE: "water"}

var main: Node
var hud: LifeHud
var stage: LifeStage
var mode := IDLE
var at := -1                 # the chapter shown, an index into `chapters`
var chapters: Array = []     # state "eon.chapters"
var replaying := false
var paused := false
var fast := false
var t := 0.0                 # seconds into the flight, the passage or the rest
var myr := 0.0               # the age shown, million years since the planet formed
var passage := {}            # LifePassages.down_to
var asked_straight := false  # the first people are asked for, past everything between

var _round := {}             # LifePassages.round_to
var _asked := -1             # the stage the world was asked to leave
var _asked_ms := 0
var _dip := 0                # 1 going dark, -1 coming back
var _dark := 0.0
var _dark_since := 0
var _grown_s := 0.0          # for how long nothing has been missing from the land behind the dark
var _cut_to := ""            # what the dark hides: "next", "rest", "still", "people"
var _sun_az := 70.0
var _sun_el := 42.0
var _hard := 0.0             # how much of the hard age is laid over the world
var _early := 0.0            # and of the air before oxygen
var _hard_tex: ImageTexture
var _hard_key := 0
var _view_before := {}       # the player's camera, to go back to after a look back
var _said := {}
var _rest_pose := {}
var _saved := -1             # the last chapter come to rest at: a new one is kept as the autosave
var _landed := false         # the camera is on its way to the homeland, and what stands there shows
var _offers: Array = []      # what nature leaves open before the first camps, still to be asked

# The journey holds the view: the camera, the clock and what stands on the land are its own.
var playing: bool:
	get:
		return mode != IDLE and mode != SHAPE


func setup(main_node: Node) -> void:
	main = main_node
	name = "LifeJourney"
	stage = LifeStage.new()
	stage.setup(main)
	hud = LifeHud.new()
	hud.name = "LifeHud"
	hud.setup(self)


# --- What the simulation says -------------------------------------------------------------

# The stage the world stands at: the ages' own, or the last once the people are there.
func stage_now() -> int:
	if main.state.has("journey"):
		return int(main.state["journey"]["stage"])
	return chapters.size() - 1 if main.locked() and not chapters.is_empty() else -1


func _read_chapters() -> void:
	chapters = main.state.get("eon", {}).get("chapters", [])


# What is planned beyond the stage: as the last change to the world would have it, once that is worked out.
func planned(i: int) -> Dictionary:
	var out: Dictionary = main.state.get("journey", {}).get("outlook", {})
	if not replaying and out.get("ready", false) and out.get("valid", false) and int(main.state["journey"]["edits"]) > 0:
		var list: Array = out["chapters"]
		if i < list.size():
			return list[i]
	return chapters[i] if i >= 0 and i < chapters.size() else {}


func chapter_now() -> Dictionary:
	return chapters[at] if at >= 0 and at < chapters.size() else {}


func end_myr() -> float:
	return float(chapters[-1]["years"]) / 1e6 if not chapters.is_empty() else 0.0


# Whether the ground the camera is over is still before the first people: nothing they made shows.
func before_people() -> bool:
	return playing and mode != ASK and not _landing()


func _landing() -> bool:
	return mode == DOWN and not chapters.is_empty() and int(chapter_now()["kind"]) == LifePassages.PEOPLE \
		and t > float(passage.get("close_to", INF)) + 1.2


# --- Setting out ----------------------------------------------------------------------------

# The world is handed to the ages (main.begin_age_of_life has saved it): the first chapter follows
# as soon as the simulation has worked them out.
func begin() -> void:
	replaying = false
	asked_straight = false
	mode = WAITING
	at = -1
	t = 0.0
	paused = false
	fast = false
	_rest_pose = LifeFlight.pose_of(main.rig)
	_enter_view()
	hud.waiting()
	LifeStage.fetch()
	_said = {}
	_say("begin")


# A game opened in the middle of the ages: at rest where it was left.
func resume() -> void:
	replaying = false
	_read_chapters()
	if chapters.is_empty():
		return
	at = stage_now()
	_saved = at
	_enter_view()
	LifeStage.fetch()
	_said = {}
	_say("begin")
	_come_to_rest()
	_dark = 1.0
	_dark_since = Time.get_ticks_msec()
	_grown_s = 0.0
	_dip = -1   # out of the dark, once what is seen there stands
	hud.veil(1.0)


# Looks at chapters already lived through, from `i` on: the world stays as it is.
func replay(i := 0) -> void:
	_read_chapters()
	if chapters.is_empty() or i > stage_now():
		return
	if mode == IDLE or mode == SHAPE:
		_view_before = {"at": main.rig.target, "dist": main.rig.dist, "heading": main.rig.heading, "tilt": main.rig.tilt}
	else:
		stage.leave()
	replaying = true
	paused = false
	at = i - 1
	_enter_view()
	myr = float(chapters[maxi(i - 1, 0)]["years"]) / 1e6
	if UiMotion.reduced():
		at = i
		_dip_to("still")
	else:
		_go_round(LifeFlight.pose_of(main.rig))


func _enter_view() -> void:
	main.hand.abort()
	main.hand.take("")
	main.set_tool(-1)
	main.ui.visible = false
	main.ui.shell.close()
	main.globe.set_life_growth(LifePassages.GROW_MYR)
	main.globe.set_life_marker(Vector3.UP, 0.0, 1.0)
	main.globe.set_known_shown(false)
	main.society_view.sync(main.state)
	hud.open()


# Leaves the view to the player.
func _leave_view() -> void:
	mode = IDLE
	main.region_view.ahead = []
	stage.dismiss()
	hud.close()
	_say("leave")
	main.rig.release()
	main.sun_hold = Vector3.ZERO
	main.globe.set_film_eon(-1.0)
	main.globe.set_known_shown(true)
	_lay_hard(0.0)
	_lay_early(0.0)
	if main.locked():
		main.globe.set_life_growth(0.0)
	main.society_view.sync(main.state)


func _exit_tree() -> void:
	stop()


# Another planet, or the end: nothing of the journey stays.
func stop() -> void:
	_hard_tex = null
	_hard_key = 0
	if mode == IDLE and not hud.visible:
		if stage != null:
			stage.forget()
		return
	_dip = 0
	_dark = 0.0
	hud.veil(0.0)
	_leave_view()
	stage.forget()
	replaying = false
	main.globe.set_life_growth(0.0)


# --- What the player asks for ------------------------------------------------------------------

func toggle_pause() -> void:
	if not playing or mode == WAITING:
		return
	if mode == REST:
		go_on()
		return
	paused = not paused
	hud.sync()


# The keys while the journey holds the view.
func key(event: InputEvent) -> void:
	if hud.asking():
		if Controls.pressed(event, "pause") or Controls.pressed(event, "cancel"):
			leave_alone()
		return
	if Controls.pressed(event, "pause"):
		toggle_pause()
	elif Controls.pressed(event, "speed_up"):
		set_fast(true)
	elif Controls.pressed(event, "speed_down"):
		set_fast(false)
	elif Controls.pressed(event, "cancel"):
		if mode == REST:
			main.pause_menu.open()
		else:
			skip_all()


func set_fast(on: bool) -> void:
	fast = on
	hud.sync()


# From a rest: on to the next chapter, or out of a look back.
func go_on() -> void:
	if mode == SHAPE:
		_put_tools_down()
	elif mode != REST:
		return
	paused = false
	if replaying and at >= _last_replayed():
		_end_replay()
		return
	if at >= chapters.size() - 1:
		return
	if UiMotion.reduced():
		if stage.covers():
			_ask(false)   # or in the dark: the land would change before the eye
		_dip_to("next")
	else:
		if not int(planned(at + 1).get("kind", -1)) in [LifePassages.PRESSURE, LifePassages.PEOPLE]:
			_ask(false)
		var covered := stage.covers()
		stage.leave()
		_go_round(LifeFlight.pose_of(main.rig))
		t = -HOLD if covered else 0.0


func _last_replayed() -> int:
	return stage_now()


# Straight to the first people: every chapter between is lived through by the simulation, and none is shown.
func straight_to_people() -> void:
	if replaying or not main.state.has("journey"):
		return
	if mode == SHAPE:
		_put_tools_down()
	asked_straight = true
	paused = false
	hud.going_to_people()
	_ask(true)
	_dip_to("people")


# Ends the whole sequence: straight to the first people, or out of a replay.
func skip_all() -> void:
	if replaying:
		_end_replay()
	elif main.state.has("journey"):
		straight_to_people()
	else:
		skip()


# Past this passage, to where it comes to rest.
func skip() -> void:
	if _dip != 0 or not (mode == ROUND or mode == DOWN):
		return
	if mode == ROUND:
		if _asked != at:
			_ask(false)
		_dip_to("next")
	else:
		_dip_to("people" if int(chapter_now()["kind"]) == LifePassages.PEOPLE and not replaying else "rest")


# The tools come out: the camera draws back until the land around lies open, and is the player's.
func shape() -> void:
	if mode != REST or replaying or not can_shape():
		return
	var wait := HOLD if stage.covers() else 0.0
	stage.leave()
	mode = SHAPE
	_clears()
	hud.open_shaping()
	var here: Vector3 = main.rig.target
	main.rig.release(1.2)
	main.sun_hold = Vector3.ZERO
	main.rig.fly_to(here, maxf(LAND_SEEN, main.rig.dist), 2.4, 0.0, wait)
	main.ui.visible = not main.interface_hidden
	main.ui.on_age_opened(FIRST_PAGE.get(int(chapter_now()["kind"]), "land"))


# The world is shaped in clear air.
func _clears() -> void:
	if _early > 0.0:
		create_tween().tween_method(func(v: float):
			if mode == SHAPE:
				_lay_early(v), _early, 0.0, 1.6)


# The view is the journey's again, from wherever the player left the camera.
func _put_tools_down() -> void:
	_enter_view()
	_rest_pose = LifeFlight.pose_of(main.rig)
	mode = REST


func can_shape() -> bool:
	var j: Dictionary = main.state.get("journey", {})
	if j.is_empty() or replaying:
		return false
	for id in j["tools"]:
		if j["tools"][id]["allowed"]:
			return true
	return false


# This chapter as it was before anything in it was changed.
func restore() -> void:
	main.hand.abort()
	main.sim.restore_age()


func _ask(straight: bool) -> void:
	if replaying:
		return
	_asked = stage_now()
	_asked_ms = Time.get_ticks_msec()
	main.sim.advance_age(_asked, straight)


func _end_replay() -> void:
	replaying = false
	if main.state.has("journey"):
		_read_chapters()
		at = stage_now()
		_dip_to("rest")
		return
	_leave_view()
	main.ui.visible = not main.interface_hidden
	if not _view_before.is_empty():
		main.rig.frame(_view_before["at"], _view_before["dist"], _view_before["heading"], _view_before["tilt"])
		main.region_view.sync_now()
	main.meet_people(true)   # they are still waiting for a name, if this was looked at before it


# --- Frame by frame ----------------------------------------------------------------------------

# Called by the main scene once a frame, before the camera is placed.
func direct(delta: float) -> void:
	if mode == IDLE:
		return
	delta = minf(delta, 0.1)
	if mode == SHAPE:
		hud.sync()
		if stage.active():
			stage.advance(delta)
		return
	_run_dip(delta)
	var step := 0.0 if paused else delta * (FASTER if fast else 1.0)
	match mode:
		WAITING:
			t += delta
			if stage_now() >= 0 and not main.state.get("busy", false):
				_read_chapters()
				if not chapters.is_empty():
					at = 0
					myr = float(main.state.get("time_years", 0.0)) / 1e6
					if UiMotion.reduced():
						_dip_to("rest")
						mode = DOWN
						_lay_passage()
					else:
						_go_down(LifeFlight.pose_of(main.rig))
		ROUND:
			_step_round(step)
		DOWN:
			_step_down(step)
		REST:
			t += delta
			_drift(delta)
	if stage.active():
		stage.advance(step if mode != REST else delta)
		hud.sight(stage.caption)
		if stage.cue != "" and Game.soundscape:
			Game.soundscape.life(stage.cue, chapter_now())
	hud.sync()


# How fast the weather goes by: it races while the ages do.
func rush() -> float:
	if paused and mode != REST:
		return 0.0
	if mode != ROUND or UiMotion.reduced():
		return 1.0
	return 1.0 + RUSH * smoothstep(1.0, 4.5, t)


func _go_round(from: Dictionary) -> void:
	mode = ROUND
	main.region_view.ahead = []
	t = 0.0
	_said = {}
	_sun_az = _sun_now(from).x
	_sun_el = _sun_now(from).y
	_round = LifePassages.round_to(planned(at + 1), from, main)
	_round["myr"] = myr
	_round["hard_from"] = _hard
	_round["early_from"] = _early
	hud.flying()


# Where the sun stands from the camera now (degrees from the heading, and up), so that a flight
# begins in the light it finds.
func _sun_now(pose: Dictionary) -> Vector2:
	var f := RegionView.frame_at(CameraRig._vec(pose["at"]))
	var s: Vector3 = main.sun_direction.normalized()
	var az := atan2(s.dot(f[2]), s.dot(f[1])) - float(pose["heading"])
	return Vector2(rad_to_deg(wrapf(az, -PI, PI)), rad_to_deg(asin(clampf(s.dot(f[0]), -1.0, 1.0))))


func _step_round(step: float) -> void:
	t += step
	if t >= 0.0:
		_say("round", planned(at + 1))
	var flight: LifeFlight = _round["flight"]
	var leave: float = _round["leave"]
	if t > float(_round["seconds"]) - 1.0:
		t -= float(_round["turn"])
	var next := planned(at + 1)
	var target := minf(lerpf(float(_round["myr"]), float(next.get("years", myr * 1e6)) / 1e6, LEAD), float(_round["until"]))
	var gone := smoothstep(0.8, leave, t)
	myr = maxf(myr, lerpf(float(_round["myr"]), target, gone))
	if at >= 0 and int(chapter_now()["kind"]) == LifePassages.PRESSURE:
		# The simulation's world is the hard one until it is asked on: the film's own comes over it on the way up.
		_hard = maxf(float(_round["hard_from"]), smoothstep(0.1, 1.5, t)) * (1.0 - smoothstep(2.4, 5.6, t))
	else:
		_hard = float(_round["hard_from"]) * (1.0 - smoothstep(1.4, 5.0, t))
	if not next.is_empty() and int(next["kind"]) == LifePassages.PRESSURE:
		# The hard age comes in while the whole planet is in view, over the world as it was; the
		# simulation's own takes its place once it is asked for.
		if replaying or stage_now() <= at:
			_hard = smoothstep(1.2, 5.4, t)
		if t > 5.2 and _asked != at:
			_ask(false)
		leave = maxf(leave, 6.4)
	elif t > 2.6 and _asked != at:
		_ask(false)   # the people's land is laid out anew: from up here nobody sees it
	_light(flight, maxf(t, 0.0), lerpf(_sun_az, 64.0, smoothstep(0.0, 3.0, t)), lerpf(_sun_el, 40.0, smoothstep(0.0, 3.0, t)), INF)
	flight.fly(main.rig, maxf(t, 0.0))
	main.globe.set_film_eon(myr)
	_lay_hard(_hard)
	# (It comes slowly over the world as it was made; after an age was shaped in clear air, at once.)
	_lay_early(lerpf(float(_round["early_from"]), _early_at(at + 1), smoothstep(0.1, 1.8, t) if at > 0 and _early_at(at) > 0.0 and float(_round["early_from"]) < 0.5 else smoothstep(1.4, 5.6, t)))
	if at == 0:
		hud.passing(t > 2.2 and t < leave, "A young sky", "There is no oxygen in the air yet. A thin haze hangs there, and iron greens the sea.")
	if _refused():
		_turned_back()
	elif t >= leave and _arrived() and _dip == 0:
		var pose := flight.pose(t)
		at += 1
		_read_chapters()
		_go_down(pose)


# The next chapter is there: the simulation's world stands at it and the globe shows it.
func _arrived() -> bool:
	if replaying:
		return true
	if stage_now() <= at or main.state.get("busy", false) or int(main.state.get("journey", {}).get("settling", 0)) != 0:
		return false
	# The way down is laid over the land as it will be drawn, its rivers' valleys with it.
	return mode != ROUND or not main.in_ages() or not main.society_view.planet_rivers_behind() or Time.get_ticks_msec() - _asked_ms > RIVERS_MS


# The simulation would not go on (the land the people need is gone, say): back to the tools, with why.
func _refused() -> bool:
	return not replaying and _asked >= 0 and stage_now() == _asked and not main.state.get("busy", false) \
		and String(main.state.get("journey", {}).get("refusal", "")) != "" and Time.get_ticks_msec() - _asked_ms > 500


func _turned_back() -> void:
	_asked = -1
	asked_straight = false
	_dip = 0
	_dark = 0.0
	hud.veil(0.0)
	at = stage_now()
	myr = float(chapter_now()["years"]) / 1e6
	main.globe.set_film_eon(myr)
	mode = REST
	shape()


func _go_down(from: Dictionary) -> void:
	mode = DOWN
	t = 0.0
	_said = {}
	_landed = false
	_lay_passage(from)
	hud.flying()


func _lay_passage(from := {}) -> void:
	var before: Dictionary = chapters[at - 1] if at > 0 else {}
	passage = LifePassages.down_to(main, chapter_now(), before, from if not from.is_empty() else LifeFlight.pose_of(main.rig), myr)
	passage["hard_from"] = _hard
	stage.prepare(chapter_now(), passage)


func _step_down(step: float) -> void:
	t += step if _dip == 0 or not stage.awaited() else 0.0
	_show_passage(minf(t, float(passage["seconds"])))
	if _landing() and not _landed:
		_landed = true
		main.society_view.sync(main.state)
	if _dip != 0:
		return
	if UiMotion.reduced() and t < float(passage["close_to"]) and t >= _still_ends() - DIP:
		_dip_to("rest")
	elif t >= float(passage["seconds"]):
		if int(chapter_now()["kind"]) == LifePassages.PEOPLE and not replaying:
			_meet_them()
		elif int(chapter_now()["kind"]) == LifePassages.WORLD and not replaying:
			# The world as it was made asks for nothing more to be done to it: on.
			if UiMotion.reduced():
				_dip_to("next")
			else:
				_ask(false)
				_go_round((passage["flight"] as LifeFlight).pose(float(passage["seconds"])))
		else:
			_rest()


# The picture at a moment of a passage.
func _show_passage(x: float) -> void:
	var flight: LifeFlight = passage["flight"]
	myr = maxf(myr, _keyed(passage["eon"], x)) if not replaying else _keyed(passage["eon"], x)
	main.globe.set_film_eon(myr)
	var az := _keyed_col(passage["sun"], x, 1)
	var el := _keyed_col(passage["sun"], x, 2)
	_light(flight, x, az, el, float(passage["sun_rests"]))
	if int(chapter_now()["kind"]) == LifePassages.PRESSURE:
		_hard = 1.0 if replaying else 0.0
	else:
		_hard = 0.0
	_lay_hard(_hard)
	_lay_early(_keyed(passage["early"], x) if passage.has("early") and x >= float(passage["early"][0][0]) else _early_at(at))
	flight.fly(main.rig, x)
	if x >= float(passage["way"]):
		_say("way")
	for c in passage.get("cues", []):
		if x >= c[0] and mode == DOWN and x < float(passage["seconds"]):
			_say(c[1])
	if Engine.get_process_frames() % 6 == 0:
		main.region_view.ahead = AHEAD_S.filter(func(s): return x + s <= flight.seconds + 0.3).map(func(s): return flight.view(main.rig, x + s))
	var close: float = passage["close"]
	if close >= 0.0:
		stage.show_at(x - close, float(passage["close_to"]) - x)
	hud.arrived(x >= float(passage["arrive"]))
	for s in passage.get("sights", []):
		if x >= s[0]:
			hud.sight(s[2] if x < s[1] else "")


func _rest() -> void:
	mode = REST
	main.region_view.ahead = []
	t = 0.0
	_rest_pose = (passage["flight"] as LifeFlight).pose(float(passage["seconds"]))
	hud.resting()
	_say("rest")
	# A chapter reached is a place to come back to.
	if not replaying and stage_now() != _saved and Game.settings.autosave_minutes > 0 and not Game.automated:
		main.save_moment()
	_saved = stage_now()


# At rest the view goes on turning, slowly: the world has not stopped, only the years.
func _drift(delta: float) -> void:
	if _dip != 0 and _dark >= 1.0:
		return
	var s := _rest_pose
	if s.is_empty():
		return
	if not UiMotion.reduced():
		s["heading"] = float(s["heading"]) + delta * deg_to_rad(0.55) * smoothstep(0.0, 4.0, t)
	var flight: LifeFlight = passage["flight"]
	main.rig.drive(s["at"], flight._stand[flight.samples() - 1], s["dist"], s["heading"], s["tilt"], 0.0, 0.0)


func _meet_them() -> void:
	_offers = _open_offers()
	_ask_next()


# --- What nature leaves open ------------------------------------------------------------------------

# Before the first camps are named, up to three things may still go one way or another (state
# "eon": a herd that could cross in the ice age, the range of the nearest herd, one more wild
# lineage that could live on near the camps). Each is asked once; left alone, nature decides.
func _open_offers() -> Array:
	var eon: Dictionary = main.state.get("eon", {})
	var out := []
	for id in ["glaciation", "herd", "refuge"]:
		if not (eon.get(id, {}) as Dictionary).is_empty():
			out.append([id, eon[id]])
	return out


func _ask_next() -> void:
	if _offers.is_empty():
		hud.close_card()
		main.globe.set_life_marker(Vector3.UP, 0.0, 1.0)
		_leave_view()
		main.rig.fly_to(chapter_now()["place"], main.LAND_DIST, 1.6)
		finished.emit()
		return
	mode = ASK
	main.rig.release()
	main.sun_hold = Vector3.ZERO
	var id: String = _offers[0][0]
	var o: Dictionary = _offers[0][1]
	var radius: float = main.state["params"]["radius_km"]
	var where: Vector3 = o["to"] if id == "glaciation" else o["direction"]
	var reach := 380.0 if id == "glaciation" else float(o["radius_km"])
	main.globe.set_life_marker(where, reach, radius, Palette.LIFE_RING)
	main.rig.fly_to(where, clampf(reach * 4.2 / radius, 0.09, 1.4), 2.6)
	match id:
		"glaciation":
			hud.ask("The great glaciation", Game.sentence(String(o["name"])),
				"The sea falls as ice gathers. A shelf joins two shores, and this herd could cross before the sea returns. The ring marks the far shore; only suitable ground there can keep them.",
				[["Help the herd cross", "", func(): _settle("The herd crossed, and stayed when the sea rose again.", func(): main.sim.glaciation(true))]], leave_alone)
		"herd":
			var options := []
			for change in [1, -1]:
				options.append(["%s (%d km)" % ["Open a passage" if change > 0 else "Close a passage", roundi(float(o["radius_km"]) * (1.0 + change * 0.5))], "",
					func(): _settle("The herd's range has changed.", func(): main.sim.herd_passage(change))])
			hud.ask("The last migration", Game.sentence(String(o["name"])),
				"The nearest wild herd ranges up to %d km from here. Open a passage to new grazing, or close one and keep it near." % roundi(float(o["radius_km"])), options, leave_alone)
		"refuge":
			var options := []
			for option in o["options"]:
				options.append([Game.sentence(String(option["name"])), "%s. If people ever tame it: %s." % [Game.sentence(String(option["wild"])), option["role"]],
					func(): _settle("Wild %s lives on near the first camps." % option["name"], func(): main.sim.choose_refuge(option["kind"]))])
			hud.ask("A refuge near the first camps", "Room for one more lineage",
				"One more wild lineage could live on here as the climate shifts. Shelter one, or leave the land as it is. Only suitable ground within %d km can support it." % int(o["radius_km"]), options, leave_alone)


func _settle(words: String, order: Callable) -> void:
	if _offers.is_empty():
		return
	order.call()
	_offers.pop_front()
	main.ui.flash(words)
	_ask_next()


func leave_alone() -> void:
	if _offers.is_empty():
		return
	_decline(_offers.pop_front()[0])
	_ask_next()


func _decline(id: String) -> void:
	match id:
		"glaciation":
			main.sim.glaciation(false)
		"herd":
			main.sim.herd_passage(0)
		"refuge":
			main.sim.choose_refuge(-1)


# --- Cuts ----------------------------------------------------------------------------------------

func _dip_to(what: String) -> void:
	_cut_to = what
	_dip = 1


func _run_dip(delta: float) -> void:
	if _dip == 0:
		return
	if _dip == 1:
		_dark = minf(_dark + delta / DIP, 1.0)
		if _dark >= 1.0 and _cut():
			_dip = -1
			_dark_since = Time.get_ticks_msec()
			_grown_s = 0.0
	elif not stage.awaited() and (_dark < 1.0 or stage.covers() or _grown(delta)):
		_dark = maxf(_dark - delta / (DIP * 1.4), 0.0)
		if _dark <= 0.0:
			_dip = 0
	hud.veil(smoothstep(0.0, 1.0, _dark))


# What stands on the land the dark opens on is there, or has been waited for long enough. (Asked for a moment
# running: in the first frames after a cut nothing is missing yet, because nobody has looked.)
func _grown(delta: float) -> bool:
	var land: SocietyView = main.society_view
	var whole: bool = main.region_view.is_settled() and (not main.region_view.low or land.scenery.settled() and not (main.in_ages() and land.planet_rivers_behind()))
	_grown_s = _grown_s + delta if whole else 0.0
	return _grown_s > 0.2 or Time.get_ticks_msec() - _dark_since > GROWN_MS


# Behind the dark: true once what it was waiting for is there and shown.
func _cut() -> bool:
	match _cut_to:
		"next":
			if _asked != at:
				_ask(false)
			if _refused():
				_turned_back()
				return true
			if not _arrived():
				return false
			at += 1
			_read_chapters()
			if int(chapter_now()["kind"]) == LifePassages.PEOPLE and not replaying and not UiMotion.reduced():
				_cut_to = "people"
				return _cut()
			_come_to_rest(UiMotion.reduced())
		"rest", "still":
			_read_chapters()
			_come_to_rest(_cut_to == "still")
		"people":
			if _refused():
				_turned_back()
				return true
			if not main.locked() or main.state.get("busy", false):
				return false
			_read_chapters()
			at = chapters.size() - 1
			myr = end_myr()
			_said = {}
			_say("rest")
			for o in _open_offers():
				_decline(o[0])
			_leave_view()
			main.come_down(true, chapter_now()["place"])
			main.region_view.sync_now()
			finished.emit()
	return true


# When a close view that the passage leaves behind has been looked at.
func _still_ends() -> float:
	return float(passage["close_to"]) - LifeStage.CLOSE_S


# The last picture of the chapter's passage, at once. `still`: its close view first, if that would be over by then;
# the dark leads on from it (_step_down).
func _come_to_rest(still := false) -> void:
	stage.leave(true)
	var years := float(chapter_now()["years"]) / 1e6
	myr = float(chapters[maxi(at - 1, 0)]["years"]) / 1e6
	var place: Vector3 = chapter_now()["place"]
	main.rig.frame(place, 1.2, 0.0)
	mode = DOWN
	_hard = 0.0
	_lay_passage()
	myr = years
	if still and float(passage["close_to"]) < INF:
		_said = {}
		_landed = false
		hud.flying()
		t = _still_ends() - STILL_S
		_show_passage(t)
		return
	_said = {"way": true}
	t = float(passage["seconds"])
	_show_passage(t)
	if int(chapter_now()["kind"]) == LifePassages.WORLD and not replaying:
		return
	if int(chapter_now()["kind"]) == LifePassages.PEOPLE and not replaying:
		_say("rest")   # their land; they are named from here (_step_down)
	else:
		_rest()
	main.region_view.sync_now()


# --- What the passages are made of ------------------------------------------------------------------

static func _keyed(keys: Array, x: float) -> float:
	return _keyed_col(keys, x, 1)


static func _keyed_col(keys: Array, x: float, c: int) -> float:
	if x <= float(keys[0][0]):
		return keys[0][c]
	for i in range(1, keys.size()):
		if x < float(keys[i][0]):
			var u := (x - float(keys[i - 1][0])) / (float(keys[i][0]) - float(keys[i - 1][0]))
			return lerpf(keys[i - 1][c], keys[i][c], smoothstep(0.0, 1.0, u))
	return keys[-1][c]


# The light goes with the camera while the ages fly by, and stands still once time slows.
func _light(flight: LifeFlight, x: float, az: float, el: float, rests: float) -> void:
	var when := minf(x, rests)
	var f := RegionView.frame_at(CameraRig._vec(flight.place(when)))
	var a := flight.heading_at(when) + deg_to_rad(az)
	var e := deg_to_rad(el)
	main.sun_hold = ((f[0] as Vector3) * sin(e) + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * cos(e)).normalized()


# The hard age laid over the world: ice over the land it took, and the green gone from it.
func _lay_hard(amount: float) -> void:
	if amount > 0.0:
		var key: int = main.sim.get_texture_survival_key()
		if key != _hard_key or _hard_tex == null:
			_hard_key = key
			var bytes: PackedByteArray = main.sim.get_texture_survival()
			var w: int = main.sim.get_texture_width()
			if bytes.is_empty() or w <= 0:
				amount = 0.0
			else:
				_hard_tex = ImageTexture.create_from_image(Image.create_from_data(w, bytes.size() / (2 * w), false, Image.FORMAT_RG8, bytes))
				main.globe._set_surface("hard_age", _hard_tex)
	main.globe.set_hard_age(amount)


# What there is of the air before oxygen on the way down to a chapter: all of it from the first life until
# the air changes, and none over the world as it was made.
func _early_at(i: int) -> float:
	return 1.0 if i >= 0 and i < chapters.size() and int(chapters[i]["kind"]) in [LifePassages.FIRST_LIFE, LifePassages.OXYGEN] else 0.0


func _lay_early(amount: float) -> void:
	_early = amount
	main.globe.set_early_air(amount)


# The sound of it (soundscape.gd): each cue once a flight.
func _say(cue: String, chapter := chapter_now()) -> void:
	if _said.has(cue):
		return
	_said[cue] = true
	if Game.soundscape:
		Game.soundscape.life(cue, chapter)


# How loud the world itself is from here: [wind, embers, the sea on its shore, the sea from under it].
func sounds() -> Array:
	var km := 1.0 / float(main.state["params"]["radius_km"])
	var low := 1.0 - smoothstep(30.0 * km, 900.0 * km, main.rig.dist)
	var under := stage.depth()
	var kind := int(chapter_now().get("kind", -1))
	var coast := 1.0 - smoothstep(3.0 * km, 45.0 * km, main.rig.dist) if kind in [LifePassages.FIRST_LIFE, LifePassages.OXYGEN, LifePassages.ASHORE] else 0.0
	var wind := 0.045 + 0.10 * low + (0.09 * low if kind == LifePassages.PRESSURE else 0.0)
	var here := [wind, 0.0, 0.42 * coast, 0.0]
	var there := stage.hears()
	for i in here.size():
		here[i] = lerpf(here[i], there[i], stage.shown())
	return here
