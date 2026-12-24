# Follows a real load along the way it went (SimCore.route_story: the last season's load between two places;
# SimCore.trade_way: the way as drawn). What carries it there (a cart, a pack train with its walkers, a skiff,
# a boat) goes through the middle of the view, close to the ground where it sets out, changes from land to
# water, passes a village or a river crossing and comes in, and higher and faster between. Nothing happens on
# the way that the simulation did not record: goods, amounts, days, stops and crossings are the load's own.
# The route's page (shell/route_view_page.gd) starts and stops it and says how it goes.
extends Node3D

enum Stage { WAITING, GOING_THERE, UNDER_WAY }

const NEAR_KM := 0.18            # how low the view is where the load sets out and comes in
const PASS_KM := 0.45            # and where it passes something
const HIGH_KM := 14.0
const CLIMB := 0.8               # km up for each km from the nearest of those
const LARGER := 1.6             # than life, so a load and its people are made out from there
const LONGEST_S := 60.0          # the whole way, less the rests
const RESTS := [2.0, 1.4, 3.0]   # seconds at the start, at each stop and at the end
const MOST_PASSED := 3
const LAND := 0
const RIVER := 1
const SEA := 2
const BY := ["overland", "by river", "by sea"]

var main: Node
var story := {}
var load_ := {}                  # the load followed: {route, from, to, good, years, sent, arrived, ...}
var following := false
var replay := true               # it came in before now: what is seen is that journey again
var stage := Stage.GOING_THERE
var _points: Array = []          # the way, unit vectors in doubles
var _km := PackedFloat64Array()  # km from the start at each
var _days := PackedFloat64Array()   # and days
var _modes := PackedByteArray()  # of each stretch, and whether it lies on water
var _afloat := PackedByteArray()
var _carts := false
var _stops: Array = []           # {km, words}: where the view comes down, first and last the ends
var _legs: Array = []            # between two of them: {from, to, seconds, at: km samples, t: shares of its time}
var _leg := 0
var _leg_s := 0.0                # seconds into the leg (below 0: resting before it)
var _s := 0.0                    # km gone
var _asked_ms := 0
var _closer := 1.0               # the wheel's share: the player may watch from nearer or farther
var _sent_dist := 0.0
var _seen_years := -1.0
var _models := {}                # what carries: name -> MultiMeshInstance3D


func setup(main_node: Node) -> void:
	main = main_node
	name = "Carrier"
	process_priority = 1         # after the camera, so the load stands exactly where this frame looks
	main.world_root.add_child(self)


# wait: time runs on, and the next load to be counted is the one followed.
func start(a: int, b: int, wait := false) -> bool:
	stop_follow()
	story = main.sim.route_story(a, b)
	load_ = story.get("load", {})
	if load_.is_empty():
		return false
	following = true
	replay = true
	stage = Stage.WAITING if wait else Stage.GOING_THERE
	_seen_years = float(load_["years"])
	_points = []
	_closer = 1.0
	_asked_ms = Time.get_ticks_msec()
	var from: Dictionary = main.sim.get_group(int(load_["from"]))
	main.travel.forget()
	main.rig.fly_to(main.society_view.village_site(from).normalized() if not from.is_empty() else (story["path"] as PackedVector3Array)[0].normalized(),
		NEAR_KM / _planet_km(), -1.0, main.ui.shell.clear_side())
	main.rig.held = true
	if wait:
		main.set_paused(false)
	return true


func stop_follow() -> void:
	if not following:
		return
	following = false
	_hide()
	main.travel.forget()


func _hide() -> void:
	for m in _models.values():
		m.visible = false


# --- What the page says ----------------------------------------------------------------------------------

# How it goes: {title, load, day, share}.
func words() -> Dictionary:
	var shell: GameShell = main.ui.shell
	var good: String = shell.good_name(int(load_["good"]))
	var from := shell.group_name(int(load_["from"]))
	var to := shell.group_name(int(load_["to"]))
	if stage == Stage.WAITING:
		return {"title": "Waiting for the next load", "load": "%s is loading %s for %s. A load is counted at the season's end, and this one goes then." % [from, good, to],
			"day": "", "share": 0.0}
	var sent := float(load_["sent"])
	var arrived := float(load_["arrived"])
	var lost := roundf(sent) - roundf(arrived)
	var out := {"title": "%s %s" % ["Replay: the load of" if replay else "The load of", _when(float(load_["years"]))],
		"load": "%s %s from %s to %s: %s, %s arrived." % [Part2Hud.num(sent), good, from, to,
			"%s lost on the way" % Part2Hud.num(lost) if lost >= 0.5 else "nothing lost on the way", Part2Hud.num(arrived)], "day": "", "share": 0.0}
	if stage == Stage.UNDER_WAY:
		var all := _days[-1]
		out["day"] = "Day %d of %d, %s%s" % [clampi(int(_at(_days, _s)) + 1, 1, maxi(1, roundi(all))), maxi(1, roundi(all)), BY[_carried()], _passing()]
		out["share"] = clampf(_s / _km[-1], 0.0, 1.0)
	return out


func _when(years: float) -> String:
	return "year %d" % Game.part2_year(years)


# What it stands at now, or is close to.
func _passing() -> String:
	for stop in _stops:
		if stop["words"] != "" and absf(_s - float(stop["km"])) < 1.5:
			return ". " + String(stop["words"])
	return ""


# --- The way ------------------------------------------------------------------------------------------------

# Lays the way out once the map has it (it comes in with the close view). False: not yet.
func _lay() -> bool:
	var way: Dictionary = main.sim.trade_way(int(load_["route"]))
	var dirs: PackedVector3Array = way.get("points", PackedVector3Array())
	_modes = way.get("modes", PackedByteArray())
	_afloat = way.get("afloat", PackedByteArray())
	_carts = way.get("carts", false)
	if dirs.size() < 2:
		if Time.get_ticks_msec() - _asked_ms < 6000:
			return false
		# A way the map no longer draws: its districts one after another.
		dirs = story["path"]
		if int(load_["from"]) != int(story["a"]["group"]):
			dirs.reverse()
		_modes = PackedByteArray()
		_modes.resize(dirs.size() - 1)
		_modes.fill(SEA if float(load_["sea_days"]) > float(load_["land_days"]) else LAND)
		_afloat = _modes.duplicate()
	_points = []
	_km = PackedFloat64Array([0.0])
	var by := [0.0, 0.0, 0.0]
	for i in dirs.size():
		_points.append(CameraRig._dnorm(CameraRig._dvec(dirs[i])))
		if i > 0:
			var step: float = maxf(CameraRig._dangle(_points[i - 1], _points[i]) * _planet_km(), 1e-6)
			_km.append(_km[-1] + step)
			by[_modes[i - 1]] += step
	var took := [float(load_["land_days"]), float(load_["river_days"]), float(load_["sea_days"])]
	_days = PackedFloat64Array([0.0])
	for i in _modes.size():
		_days.append(_days[-1] + (_km[i + 1] - _km[i]) / by[_modes[i]] * took[_modes[i]])
	_find_stops()
	_time_legs()
	return true


# Where the view comes down on the way: loads change from land to water, a village they go through, a bridge or a ferry.
func _find_stops() -> void:
	var length := _km[-1]
	var found: Array = []   # [importance, km, words]
	for i in range(1, _modes.size()):
		if (_afloat[i] == 0) != (_afloat[i - 1] == 0):
			found.append([0, _km[i], "Onto a boat" if _afloat[i] else "Off the boat"])
	var hops: PackedInt32Array = load_.get("hops", PackedInt32Array())
	for id in hops.slice(1, maxi(hops.size() - 1, 1)):
		var g: Dictionary = main.sim.get_group(id)
		if not g.is_empty():
			found.append([1, _nearest(main.society_view.village_site(g), INF), "Through %s" % main.ui.shell.group_name(id)])
	for c in main.sim.get_river_crossings():
		if int(c["kind"]) in [1, 2]:
			var at := _nearest(c["dir"], 12.0)
			if at >= 0.0 and _modes[_index(at)] == LAND:
				found.append([2, at, "Over the bridge" if int(c["kind"]) == 2 else "Across on the ferry"])
	found.sort_custom(func(x, y): return x[0] < y[0] if x[0] != y[0] else x[1] < y[1])
	_stops = [{"km": 0.0, "words": "Setting out"}, {"km": length, "words": "Come in"}]
	for f in found:
		if _stops.size() < MOST_PASSED + 2 and not _stops.any(func(s): return absf(float(s["km"]) - f[1]) < maxf(length * 0.12, 3.0)):
			_stops.append({"km": f[1], "words": f[2]})
	_stops.sort_custom(func(x, y): return x["km"] < y["km"])


# Km along the way at its nearest to a place; -1 when nowhere within `reach_km`.
func _nearest(place: Vector3, reach_km: float) -> float:
	var to := CameraRig._dnorm(CameraRig._dvec(place))
	var best := INF
	var at := -1.0
	for i in _points.size():
		var d: float = CameraRig._dangle(_points[i], to) * _planet_km()
		if d < best:
			best = d
			at = _km[i]
	return at if best <= reach_km else -1.0


# The ground goes by at a share of the view's height, the same all the way, so the eye can follow it:
# the time over a stretch is the sum of its length over the height it is seen from.
func _time_legs() -> void:
	_legs = []
	var whole := 0.0
	for i in _stops.size() - 1:
		var a := float(_stops[i]["km"])
		var b := float(_stops[i + 1]["km"])
		var at := PackedFloat64Array()
		var t := PackedFloat64Array([0.0])
		for k in 201:
			# Closer samples by the ends, where the height changes fastest.
			at.append(a + (b - a) * smoothstep(0.0, 1.0, k / 200.0))
			if k > 0:
				t.append(t[-1] + (at[k] - at[k - 1]) / _height((at[k] + at[k - 1]) * 0.5))
		whole += t[-1]
		_legs.append({"at": at, "t": t, "seconds": t[-1]})
	for leg in _legs:
		leg["seconds"] = float(leg["seconds"]) * minf(2.4, LONGEST_S / whole)
	_leg = 0
	_leg_s = -float(RESTS[0])
	_s = 0.0


func _height(km: float) -> float:
	var h := INF
	for i in _stops.size():
		var low := NEAR_KM if i in [0, _stops.size() - 1] else PASS_KM
		h = minf(h, sqrt(low * low + pow(CLIMB * (km - float(_stops[i]["km"])), 2.0)))
	var top := clampf(_km[-1] / 8.0, 1.0, HIGH_KM)
	return h * top / sqrt(h * h + top * top)


func _index(km: float) -> int:
	return clampi(_km.bsearch(km, false) - 1, 0, _modes.size() - 1)


# How it is carried where it is: a way by water goes over land to and from its landings.
func _carried() -> int:
	var i := _index(_s)
	return _modes[i] if _afloat[i] else LAND


func _at(values: PackedFloat64Array, km: float) -> float:
	var i := _index(km)
	return lerpf(values[i], values[i + 1], clampf((km - _km[i]) / (_km[i + 1] - _km[i]), 0.0, 1.0))


func _place(km: float) -> PackedFloat64Array:
	var i := _index(km)
	return CameraRig._dslerp(_points[i], _points[i + 1], clampf((km - _km[i]) / (_km[i + 1] - _km[i]), 0.0, 1.0))


# --- Each frame ---------------------------------------------------------------------------------------------

func step_follow(delta: float) -> void:
	var rig: CameraRig = main.rig
	if not rig.held:             # the player took the ground in hand
		_done("")
		return
	match stage:
		Stage.WAITING:
			var years := float(main.sim.route_story(int(story["a"]["group"]), int(story["b"]["group"])).get("load", {}).get("years", -1.0)) if _due() else _seen_years
			if years > _seen_years:
				story = main.sim.route_story(int(story["a"]["group"]), int(story["b"]["group"]))
				load_ = story["load"]
				replay = false
				stage = Stage.GOING_THERE
				_asked_ms = Time.get_ticks_msec()
		Stage.GOING_THERE:
			if not rig.flying() and _lay():
				stage = Stage.UNDER_WAY
				_sent_dist = rig._target_dist
				_closer = _sent_dist * _planet_km() / _height(0.0)
				main.travel.mark = {"at": func(): return rig.standing(), "bare": true,
					"name": "%s for %s" % [Game.sentence(main.ui.shell.good_name(int(load_["good"]))), main.ui.shell.group_name(int(load_["to"]))]}
		Stage.UNDER_WAY:
			_go_on(minf(delta, 0.1))


func _due() -> bool:
	if Time.get_ticks_msec() - _asked_ms < 500:
		return false
	_asked_ms = Time.get_ticks_msec()
	return true


func _go_on(delta: float) -> void:
	var rig: CameraRig = main.rig
	_carry(rig)
	_leg_s += delta
	if _leg >= _legs.size():
		if _leg_s >= 0.0:
			_done("%s %s came in at %s in %s." % [Part2Hud.num(float(load_["arrived"])), main.ui.shell.good_name(int(load_["good"])),
				main.ui.shell.group_name(int(load_["to"])), _when(float(load_["years"]))])
		return
	var leg: Dictionary = _legs[_leg]
	if _leg_s >= 0.0:
		var seconds: float = leg["seconds"] if not UiMotion.reduced() else 0.0   # stops only, one after another
		var share := clampf(_leg_s / seconds, 0.0, 1.0) if seconds > 0.0 else 1.0
		var t: PackedFloat64Array = leg["t"]
		var want := lerpf(share, smoothstep(0.0, 1.0, share), 0.5) * t[-1]
		var k := clampi(t.bsearch(want, false) - 1, 0, t.size() - 2)
		var at: PackedFloat64Array = leg["at"]
		_s = lerpf(at[k], at[k + 1], clampf((want - t[k]) / maxf(t[k + 1] - t[k], 1e-9), 0.0, 1.0))
		if share >= 1.0:
			_leg += 1
			_leg_s = -float(RESTS[2] if _leg >= _legs.size() else RESTS[1])
	# The wheel since the last frame: from nearer or farther, all the way on.
	_closer = clampf(_closer * rig._target_dist / _sent_dist, 0.65, 8.0)
	rig.track(_place(_s), _height(_s) * _closer / _planet_km())
	rig.side_goal = main.ui.shell.clear_side()
	_sent_dist = rig._target_dist


func _done(words_said: String) -> void:
	stop_follow()
	if words_said != "":
		main.ui.flash(words_said)
	main.ui.shell.refresh_page()


# --- What carries it ------------------------------------------------------------------------------------------

# It stands where the camera looks this frame. Seen from high up it is drawn larger, or it could not be seen.
func _carry(rig: CameraRig) -> void:
	var away := rig.dist * _planet_km()
	var metre := SceneryAssets.KM_PER_M / _planet_km() * LARGER * maxf(1.0, pow(away / NEAR_KM, 0.9))
	var span := maxf(0.02, away * 0.12)
	var ahead := _place(minf(_s + span, _km[-1]))
	var behind := _place(maxf(_s - span, 0.0))
	var up := rig.target.normalized()
	var on := Vector3(ahead[0] - behind[0], ahead[1] - behind[1], ahead[2] - behind[2])
	on = (on - up * on.dot(up)).normalized()
	var basis := Basis(on.cross(up) * metre, up * metre, -on * metre)
	var here := rig.standing_from(rig.world_origin)
	position = rig.world_origin
	_hide()
	match _carried():
		LAND:
			var load_box := _show("vehicles/wagon" if _carts else "vehicles/travois", [Transform3D(basis, here)])
			_show("people/porter_local", [
				Transform3D(basis, here + basis * Vector3(0.35, 0.0, load_box.position.z - 1.3)),
				Transform3D(basis, here + basis * Vector3(load_box.end.x + 0.7, 0.0, 0.6)),
				Transform3D(basis, here + basis * Vector3(load_box.position.x - 0.8, 0.0, 1.9))])
		RIVER:
			_show("river_craft/skiff", [Transform3D(basis, here)])
		SEA:
			_show("boats/sailing", [Transform3D(basis, here + up * metre * 2.1)])


func _show(what: String, at: Array) -> AABB:
	var node: MultiMeshInstance3D = _models.get(what)
	if node == null:
		node = MultiMeshInstance3D.new()
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.use_custom_data = true
		mm.mesh = SceneryAssets.mesh(what + "/LOD0")
		mm.instance_count = at.size()
		for i in at.size():
			mm.set_instance_custom_data(i, Color(-1.0, 8.0, 0.2 + 0.3 * i, 0.0))
		node.multimesh = mm
		node.material_override = SceneryAssets.material(main, 5)
		node.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
		node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(node)
		_models[what] = node
	for i in at.size():
		node.multimesh.set_instance_transform(i, at[i])
	node.visible = true
	return node.multimesh.mesh.get_aabb()


func _planet_km() -> float:
	return maxf(float(main.state.get("params", {}).get("radius_km", 6371.0)), 1.0)


func _process(delta: float) -> void:
	if following:
		step_follow(delta)
