# The playtester's instruments (the December 24 playtest plan's Clear Instruments): the event trace
# and the bug bundle, always there; and, in developer mode, the switches of the developer panel
# (playtest_panel.gd). They watch the game and steer its clock through commands of the simulation
# (sim/commands.h, Playtest); no save and no world knows of them.
class_name PlaytestTools
extends Node

const UNCAPPED := 0      # PlaytestAid
const NO_STOPS := 1
const RUN_TO := 2
const OBSERVE := 4       # no aid to a playtest: how the world is looked at (main.gd, observing)
const EXPERIMENT := 5    # nor this: a watcher's experimental tools (main.gd, set_experimenting)
# StopCause, in words.
const STOPS := ["", "", "news", "Carry the flame waits for a choice", "the single step asked for was taken", "the generation has passed",
	"the year asked for was reached", "what the player did was judged"]

var main: Node
var trace := EventTrace.new()
var layers := LayerSwitches.new()
var panel: PlaytestPanel
var dawn: DawnView   # only shows itself in an experimental world
var _stops_seen := -1
var _paused_seen := true
var _speed_seen := -1
var _planet_seen := -1
var _asked_by := ""       # who last asked time to stop
var _beast := -1                  # the last one gone to (next_beast)
var _writing := false


func setup(main_node: Node, ui_layer: CanvasLayer) -> void:
	main = main_node
	name = "Playtest"
	layers.main = main
	panel = PlaytestPanel.new()
	panel.name = "PlaytestPanel"
	ui_layer.add_child(panel)
	panel.setup(main, self)
	dawn = DawnView.new()
	ui_layer.add_child(dawn)
	dawn.setup(main)
	main.snapshot_applied.connect(_on_snapshot)


func _process(_delta: float) -> void:
	if not layers.off.is_empty():
		layers.keep()


# --- The clock ------------------------------------------------------------------------------------

# The core forgets the switches with each world; it is told again whenever it differs (as the Earth-years setting is).
func sync_core() -> void:
	var held: Dictionary = main.state.get("playtest", {})
	if held.is_empty() or not main.state.get("locked", false) or main.state.get("busy", false):
		return
	var uncapped: bool = Game.dev("dev_uncapped")
	if bool(held["uncapped"]) != uncapped:
		main.sim.set_playtest(UNCAPPED, uncapped, 0.0)
	var no_stops: bool = Game.dev("dev_no_stops")
	if bool(held["no_stops"]) != no_stops:
		main.sim.set_playtest(NO_STOPS, no_stops, 0.0)
	if bool(held["observing"]) != main.observing():
		main.sim.set_playtest(OBSERVE, main.observing(), 0.0)
	if bool(held["experimenting"]) != main.experimenting:
		main.sim.set_playtest(EXPERIMENT, main.experimenting, 0.0)
	if not Game.settings.developer_mode and float(held["run_to_years"]) >= 0.0:
		main.sim.set_playtest(RUN_TO, false, 0.0)


# Runs to the start of a calendar year, as the bar counts them. "" or why it can't.
func run_to_year(year: int) -> String:
	if not main.locked():
		return "There are no years to run to before the people emerge."
	if main.jumping():
		return "A generation is passing. Pause to stop it where it is."
	var to := Game.planet_years_at(year)
	if to <= float(main.state.get("era_years", 0.0)):
		return "Year %d has begun already." % year
	note("ask", "run to year %d" % year)
	main.sim.set_playtest(RUN_TO, true, to)
	return ""


func stop_run() -> void:
	main.sim.set_playtest(RUN_TO, false, 0.0)
	main.set_paused(true)


# The calendar year a run is on its way to; 0 for none.
func running_to() -> int:
	var to := float(main.state.get("playtest", {}).get("run_to_years", -1.0))
	return Game.part2_year(to + 1e-6) if to >= 0.0 else 0


# What of the playtest's hold on time the player should not forget: "" for nothing.
func held_text() -> String:
	var held: Dictionary = main.state.get("playtest", {})
	var out := PackedStringArray()
	if held.get("uncapped", false) and int(main.mode_rules().get("top_speed", 99)) < int(main.max_speed_index()):
		out.append("speed cap off")
	if held.get("no_stops", false):
		out.append("news doesn't stop time")
	if running_to() > 0:
		out.append("running to year %d" % running_to())
	return " · ".join(out)


# --- The trace -------------------------------------------------------------------------------------

func note(kind: String, text: String) -> void:
	trace.add(kind, text, float(main.state.get("era_years", -1.0)) if main.state.get("locked", false) else -1.0)


func asked_pause(paused: bool) -> void:
	var by := EventTrace.caller(["set_paused"])
	if paused:
		_asked_by = by
	note("ask", ("time to stop" if paused else "time to run") + _by(by))


func flew(to: Vector3, dist: float, cut: bool) -> void:
	var at := CameraRig.lat_lon_of(to)
	note("flight", "%s to %s, %.2f km off%s" % ["cut" if cut else "flew", place_text(at), dist * ViewLine.planet_km(main), _by(EventTrace.caller(["fly_to", "focus_on"]))])


# What a click did: `hit` in words, with where it landed.
func clicked(screen_pos: Vector2, dir: Vector3, hit: String) -> void:
	note("click", "%s at %d, %d%s" % [hit, screen_pos.x, screen_pos.y, "" if dir == Vector3.ZERO else " on %s" % place_text(CameraRig.lat_lon_of(dir))])


static func _by(caller: String) -> String:
	return "" if caller == "" else "  [%s]" % caller


func _on_snapshot(state: Dictionary) -> void:
	if not state.get("has_planet", false) or state.get("busy", false):
		return
	var stop: Dictionary = state.get("last_stop", {})
	var serial := int(stop.get("serial", 0))
	var paused: bool = state.get("paused", false)
	var speed := int(state.get("speed_index", 0))
	var planet := int(state.get("planet_serial", 0))
	if planet != _planet_seen:
		_planet_seen = planet
		note("world", "seed %s, %s" % [str(state.get("seed", 0)), "paused" if paused else "running"])
	else:
		if speed != _speed_seen:
			note("speed", speed_name())
		if serial > _stops_seen:
			note("stop", "time stopped: %s" % _why(state, stop))
		elif paused and not _paused_seen:
			note("stop", "time stopped with the age")
		if _paused_seen and not paused:
			note("start", "time runs at %s" % speed_name())
	_stops_seen = serial
	_paused_seen = paused
	_speed_seen = speed


func _why(state: Dictionary, stop: Dictionary) -> String:
	var cause := int(stop.get("cause", 0))
	if cause == 1:
		return "asked" + _by(_asked_by)
	if cause == 2:
		return "news, “%s”" % String(state.get("society", {}).get("interrupt", {}).get("text", ""))
	return STOPS[cause] if cause < STOPS.size() else "cause %d" % cause


# --- The view ----------------------------------------------------------------------------------------

static func place_text(at: PackedFloat64Array) -> String:
	return "%.4f° %s, %.4f° %s" % [absf(at[0]), "N" if at[0] >= 0.0 else "S", absf(at[1]), "E" if at[1] >= 0.0 else "W"]


func speed_name() -> String:
	var names: PackedStringArray = main.state.get("speed_names", PackedStringArray())
	var i := int(main.state.get("speed_index", 0))
	return names[i] if i < names.size() else "?"


# The camera and the clock in words (also in a bug bundle).
func readout() -> Array:
	var rig: CameraRig = main.rig
	var km := ViewLine.planet_km(main)
	var eye: float = rig.eye().length()
	var s: Dictionary = main.state
	var when := "Planet %s old" % Game.format_age(float(s.get("time_years", 0.0)))
	if s.get("locked", false):
		var so: Dictionary = s.get("society", {})
		when = "Year %d, %s (%.3f years on)" % [Game.part2_year(s["era_years"]), Part2Hud.SEASON_NAMES[clampi(int(so.get("season_of_year", 0)), 0, 3)], s["era_years"]]
	return [
		"Distance %s, height %s over the ground, %s over the sea" % [_km(rig.dist * km), _km((eye - rig._pivot_shown) * km), _km((eye - 1.0) * km)],
		"Looking at %s" % place_text(rig.lat_lon()),
		"Heading %.0f°, tilt %.0f° above the horizon" % [fposmod(rad_to_deg(rig.heading), 360.0), rad_to_deg(rig.tilt)],
		when,
		"%s%s" % [speed_name(), ", paused" if s.get("paused", false) else ""],
		"%s graphics, %d frames/s" % [GraphicsQuality.NAMES[GraphicsQuality.level()], Engine.get_frames_per_second()],
	]


static func _km(v: float) -> String:
	return "%.0f m" % (v * 1000.0) if absf(v) < 1.0 else ("%.2f km" % v if absf(v) < 100.0 else "%.0f km" % v)


func copy_view() -> void:
	DisplayServer.clipboard_set(ViewLine.of(main))
	main.ui.flash("The view is copied: paste it into a report")


# Goes to the view on the clipboard.
func go_to_copied() -> void:
	go_to(DisplayServer.clipboard_get())


func go_to(text: String) -> void:
	var v := ViewLine.parse(text)
	if v.has("error"):
		main.ui.flash(v["error"])
		return
	ViewLine.go(main, v)
	note("view", "went to a copied view")
	var differs := ViewLine.differs(main, v)
	main.ui.flash(differs if differs != "" else "Here is the copied view")


func report_problem() -> void:
	if _writing or not main.state.get("has_planet", false) or main.state.get("busy", false):
		return
	_writing = true
	note("report", "a bug bundle was asked for")
	var made: Dictionary = await BugBundle.write(main)
	_writing = false
	if made["error"] != "":
		main.ui.flash(made["error"])
		return
	DisplayServer.clipboard_set(made["dir"])
	print("bug bundle ", made["dir"])
	main.ui.flash("Report saved, and its folder's path copied: %s" % made["dir"])


# Sets a few legendary beasts of a kind down in the nearest country that suits them. What to say.
func place_beast(kind: String) -> String:
	if not main.locked():
		return "There are no beasts to put anywhere before the people emerge."
	note("ask", "place " + kind)
	main.sim.place_beast(kind, main.rig.target)
	return "Asked for. \"Go to the next\" finds them, if this planet has any country they can live in."


# Goes to the next legendary beast alive. What to say.
func next_beast() -> String:
	var all: Array = main.sim.beasts_everywhere()
	if all.is_empty():
		return "This world has no legendary beasts now."
	_beast = (_beast + 1) % all.size()
	var b: Dictionary = all[_beast]
	main.rig.fly_to(b.at, 3.0 / float(main.state.get("params", {}).get("radius_km", 6371.0)))
	var species: Dictionary = SimCore.beast_kinds()[BeastView.ORDER.find(b.kind)]
	return "%s, %d of %d, about %.0f m long" % [species.name, _beast + 1, all.size(), b.length_m]
