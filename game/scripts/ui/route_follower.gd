# Follows a trade route's cargo along the way it travels (SimCore.route_story):
# the camera goes a stretch at a time and rests over the far end. The route's
# page (shell/route_view_page.gd) starts and stops it; Part2Hud steps it.
extends RefCounted

var main: Node
var story := {}
var following := false
var _points := PackedVector3Array()   # the drawn route's own points, when the map had them
var _follow_i := 0
var _follow_next_ms := 0


func setup(main_node: Node) -> void:
	main = main_node


func open(a: int, b: int, points: PackedVector3Array) -> bool:
	story = main.sim.route_story(a, b)
	if not story.get("valid", false):
		return false
	_points = points if points.size() >= 2 else story.get("path", PackedVector3Array())
	stop_follow()
	return true


func toggle_follow() -> void:
	if following:
		stop_follow()
		return
	if _points.size() < 2:
		return
	following = true
	_follow_i = 0
	_follow_next_ms = 0
	main.society_view.set_focus({"path": _points, "colour": Color(1.0, 0.86, 0.55, 0.95), "width_km": 2.4})


func stop_follow() -> void:
	following = false


# The camera goes along the way the goods travel, a stretch at a time, and
# rests over the far end.
func step_follow() -> void:
	if not following or _points.size() < 2:
		return
	var now := Time.get_ticks_msec()
	if now < _follow_next_ms or (main.rig and main.rig.flying()):
		return
	var stops := clampi(int(_points.size() / 6), 3, 10)
	if _follow_i > stops:
		stop_follow()
		var end: Dictionary = story["b"] if int(story.get("to", int(story["b"]["group"]))) == int(story["b"]["group"]) else story["a"]
		main.ui.flash("At %s: %s" % [String(end["place"]), ". ".join(end.get("lines", []))])
		return
	# The pin's points run from one end to the other; follow them from the goods' source.
	var forward: bool = int(story.get("from", int(story["a"]["group"]))) == int(story["a"]["group"])
	var t := float(_follow_i) / float(stops)
	var i := clampi(int(round(t * (_points.size() - 1))), 0, _points.size() - 1)
	if not forward:
		i = _points.size() - 1 - i
	main.rig.fly_to(_points[i].normalized(), clampf(main.rig._target_dist, 0.012, 0.03), 1.1)
	main.society_view.set_focus({"path": _points, "colour": Color(1.0, 0.86, 0.55, 0.95), "width_km": 2.4})
	_follow_i += 1
	_follow_next_ms = now + 1200
