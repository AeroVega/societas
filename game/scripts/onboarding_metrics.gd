# Lightweight, opt-out-safe onboarding instrumentation.
# Tracks objective timing and interaction counts during a session (never enters
# the simulation or .societas save files, and clearly distinguishes automated
# instrumentation from human blind-playtest observations).
class_name OnboardingMetrics
extends RefCounted

const STALL_MS := 20000

var active := false
var path := "custom"           # "curated" or "custom"
var tutorial_on := false
var profile_type := "fresh"    # "fresh" or "returning"
var _started_ms := 0
var _playable_ms := 0
var _last_input_ms := 0
var _guide_finished_ms := 0

var time_to_playable_s := -1.0
var time_to_first_action_s := -1.0
var time_to_first_decision_s := -1.0
var independent_after_fade := false
var independent_after_fade_s := -1.0
var stalls_over_20s := 0
var refused_attempts := 0
var steps_completed: Array[String] = []
var steps_skipped: Array[String] = []
var guide_pauses := 0
var guide_replays := 0
var help_opens := 0


func begin_session(run_path: String, with_tutorial: bool, is_returning: bool) -> void:
	active = true
	path = run_path
	tutorial_on = with_tutorial
	profile_type = "returning" if is_returning else "fresh"
	_started_ms = Time.get_ticks_msec()
	_playable_ms = 0
	_last_input_ms = 0
	_guide_finished_ms = 0
	time_to_playable_s = -1.0
	time_to_first_action_s = -1.0
	time_to_first_decision_s = -1.0
	independent_after_fade = false
	independent_after_fade_s = -1.0
	stalls_over_20s = 0
	refused_attempts = 0
	steps_completed.clear()
	steps_skipped.clear()
	guide_pauses = 0
	guide_replays = 0
	help_opens = 0


func mark_playable() -> void:
	if not active or _playable_ms > 0:
		return
	_playable_ms = Time.get_ticks_msec()
	_last_input_ms = _playable_ms
	time_to_playable_s = maxf(0.0, float(_playable_ms - _started_ms) / 1000.0)


func note_action(is_decision := false, is_independent := false) -> void:
	if not active or _playable_ms <= 0:
		return
	var now := Time.get_ticks_msec()
	if _last_input_ms > 0 and now - _last_input_ms >= STALL_MS:
		stalls_over_20s += 1
	_last_input_ms = now
	var elapsed := maxf(0.0, float(now - _playable_ms) / 1000.0)
	if time_to_first_action_s < 0.0:
		time_to_first_action_s = elapsed
	if is_decision and time_to_first_decision_s < 0.0:
		time_to_first_decision_s = elapsed
	if is_independent and _guide_finished_ms > 0 and not independent_after_fade:
		independent_after_fade = true
		independent_after_fade_s = maxf(0.0, float(now - _guide_finished_ms) / 1000.0)


func note_step_completed(tag: String) -> void:
	if active and tag != "" and not steps_completed.has(tag):
		steps_completed.append(tag)
	note_action()


func note_step_skipped(tag: String) -> void:
	if active and tag != "" and not steps_skipped.has(tag):
		steps_skipped.append(tag)
	note_action()


func note_guide_finished() -> void:
	if active and _guide_finished_ms == 0:
		_guide_finished_ms = Time.get_ticks_msec()


func note_pause() -> void:
	if active:
		guide_pauses += 1
		note_action()


func note_replay() -> void:
	if active:
		guide_replays += 1
		note_action()


func note_help() -> void:
	if active:
		help_opens += 1
		note_action()


func note_refusal() -> void:
	if active:
		refused_attempts += 1
		note_action()


func report() -> Dictionary:
	return {
		"source": "automated_instrumentation",
		"path": path,
		"tutorial_on": tutorial_on,
		"profile_type": profile_type,
		"time_to_playable_s": snappedf(time_to_playable_s, 0.01) if time_to_playable_s >= 0.0 else -1.0,
		"time_to_first_action_s": snappedf(time_to_first_action_s, 0.01) if time_to_first_action_s >= 0.0 else -1.0,
		"time_to_first_decision_s": snappedf(time_to_first_decision_s, 0.01) if time_to_first_decision_s >= 0.0 else -1.0,
		"independent_decision_after_fade": independent_after_fade,
		"independent_decision_after_fade_s": snappedf(independent_after_fade_s, 0.01) if independent_after_fade_s >= 0.0 else -1.0,
		"unprompted_stalls_20s": stalls_over_20s,
		"refused_or_invalid_attempts": refused_attempts,
		"steps_completed": steps_completed.duplicate(),
		"steps_skipped": steps_skipped.duplicate(),
		"guide_pauses": guide_pauses,
		"guide_replays": guide_replays,
		"help_opens": help_opens,
		"human_feedback_note": "Coach interventions, verbalized confusion, and self-reported overwhelm (1-10) require a real human blind playtest and are never fabricated.",
	}
