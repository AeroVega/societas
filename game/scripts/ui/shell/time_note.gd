# Why time stands still, or what it is running to: one line under the play button. The simulation
# says both (`last_stop` and `society.run_until`, sim/simulation.h), except for a stop the interface
# asked for itself, whose reason is main.pause_why.
class_name TimeNote
extends PanelContainer

const NEWS := 2          # StopCause
const RESULT := 2        # RunUntil
const DECISION := 3
const SEASON := 4
const WORDS_MIN := 150.0

var main: Node
var shell: GameShell
var _icon: UiIcons.IconView
var _words: Button
var _continue: Button
var _mute: Button
var _end: Button
var _kind := -1          # the kind of news that stopped time
var _at := Vector3.ZERO  # and where


func setup(owner_shell: GameShell) -> void:
	shell = owner_shell
	main = shell.main
	visible = false
	add_theme_stylebox_override("panel", UiTheme._elevated_box(ShellTheme.SURFACE, UiTheme.LINE_STRONG, 5, 7, 6))
	GildedOrnament.decorate(self, "card")
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	add_child(row)
	_icon = UiIcons.view("pause", 18, ShellTheme.MUTED)
	_icon.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(_icon)
	_words = ShellTheme.button("", func(): if _at != Vector3.ZERO: main.show_problem(_at), "QuietButton")
	_words.alignment = HORIZONTAL_ALIGNMENT_LEFT
	_words.clip_text = true
	_words.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	row.add_child(_words)
	_continue = ShellTheme.button("Continue", func(): main.toggle_pause(), "PrimaryButton")
	row.add_child(_continue)
	_mute = ShellTheme.button("Don't stop for this again", _never_again)
	row.add_child(_mute)
	_end = ShellTheme.button("Stop for all news", func(): main.sim.run_until(0), "QuietButton")
	_end.tooltip_text = "Time runs on, and news that matters stops it again"
	row.add_child(_end)


func sync(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var paused: bool = state.get("paused", false)
	var goal := goal_words(so)
	var why := why_stopped(state) if paused else ""
	visible = state.get("locked", false) and not main.jumping() and (why != "" or goal != "")
	if not visible:
		return
	var by_news: bool = why != "" and int(state["last_stop"]["cause"]) == NEWS
	var it: Dictionary = so.get("interrupt", {})
	_kind = clampi(int(it.get("kind", 0)), 0, Game.PAUSE_EVENTS.size() - 1) if by_news else -1
	_at = it.get("direction", Vector3.ZERO) if by_news and it.get("has_place", false) else Vector3.ZERO
	if by_news:
		var pin: Array = main.ui.INTERRUPT_PINS[_kind]
		_icon.set_kind(pin[0], pin[2])
	else:
		_icon.set_kind("pause" if paused else "play", ShellTheme.MUTED)
	_words.text = ("Stopped: " + why) if why != "" else ("Paused. Runs " + goal if paused else "Running " + goal)
	_words.tooltip_text = _words.text + ("\nClick to look there" if _at != Vector3.ZERO else "")
	_continue.visible = paused
	_continue.tooltip_text = "Time runs on " + goal if goal != "" else "Time runs on"
	# Keep strictly one burnished-gold PrimaryButton on screen when the workspace holds the main next action.
	var want_kind := "" if shell != null and shell.has_primary_footer() else "PrimaryButton"
	if String(_continue.theme_type_variation) != want_kind:
		_continue.theme_type_variation = want_kind
		UiMotion.rewire(_continue)
	_mute.visible = by_news
	if by_news:
		_mute.tooltip_text = "“%s” will be told in the news without stopping time.\nThe bell in the top bar turns it back on." % Game.PAUSE_EVENTS[_kind]
	_end.visible = why == "" and int(so.get("run_until", 0)) in [RESULT, DECISION]


# What stopped time, in words; "" when it was the player's own pause.
func why_stopped(state: Dictionary) -> String:
	var stop: Dictionary = state.get("last_stop", {})
	return main.pause_why if int(stop.get("cause", 0)) == 1 else String(stop.get("why", ""))


# What a run is waiting for ("" for ordinary time).
func goal_words(so: Dictionary) -> String:
	match int(so.get("run_until", 0)):
		RESULT:
			var w := GameShell.soonest(so)
			return "" if w.is_empty() else "until “%s” shows, %s left" % [String(w["what"]), ShellPage.seasons(int(w["seasons_left"]))]
		DECISION:
			var f: Dictionary = so.get("flame", {})
			return "until the watch ends" if int(f.get("fed", 0)) >= int(f.get("goal", 90)) else "until the next decision about the flame"
		SEASON:
			return "until this season ends"
	return ""


func _never_again() -> void:
	if _kind < 0:
		return
	Game.set_news_override(_kind, 2)
	main._sync_attention()
	main.ui.flash("“%s” no longer stops time. The bell turns it back on." % Game.PAUSE_EVENTS[_kind])
	main.toggle_pause()


# Under the play button, inside the map left clear between `left` and `right`; from the window's edge where that
# cuts the words short.
func place(left: float, right: float, top: float) -> void:
	if not visible:
		return
	var rest := get_combined_minimum_size().x - _words.custom_minimum_size.x
	var natural := _words.get_theme_font("font").get_string_size(_words.text, HORIZONTAL_ALIGNMENT_LEFT, -1, _words.get_theme_font_size("font_size")).x + 26.0
	if right - left - rest < natural:
		left = GameShell.EDGE
	var wide := clampf(natural, WORDS_MIN, maxf(WORDS_MIN, right - left - rest))
	if not is_equal_approx(wide, _words.custom_minimum_size.x):
		_words.custom_minimum_size.x = wide
	reset_size()
	var from: float = main.ui._pause_button.global_position.x - global_position.x + position.x
	position = Vector2(clampf(from, left, maxf(left, right - size.x)), top)
