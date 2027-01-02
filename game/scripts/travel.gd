# Take Me There: the one way to a place. Whatever names a place (a page, the record, the news, the
# ledger, a double-click) hands its subject here, and the camera flies until that subject stands in the
# middle of the land left clear of the workspace, at a height that shows all of it. The view then holds
# it (CameraRig.held): the wheel zooms about it and a turn goes round it, until the player moves the
# ground. A subject whose spot is only known once its land is drawn (a town's streets, a bridge over
# its river) is followed there. What has no symbol of its own on the map is ringed and named.
class_name Travel
extends Node

const CHECK_MS := 200
const DISTRICT_KM := 45.0        # a valley or a hill: its district and what lies round it
const BRIDGE_KM := 0.7
const STREET_KM := 0.045
const LAND_KM := 2.0
const HERD_KM := 0.22
const LONG_S := 1.8             # a flight this long says how to skip the rest of it
const HIGHEST := 0.05            # going over to a place, no higher than the land's own view (globe radii)
const FROM_ORBIT := 0.6          # how high a place no one knows yet is seen from
# Events of the land itself, which its valley shows (sim RecordKind): the player's own acts, a river moved, ground reshaped, salt laid
# bare, an upheaval. Any other is about whoever lives there.
const LAND_KINDS := [2, 14, 16, 17, 20]

var main: Node
var mark := {}                   # {direction, name}: the place come to, where the page on view rings no other
var _where := Callable()         # where the place held stands, as the land there is drawn
var _checked_ms := 0
var _told := false
var _herd_at := Vector3.ZERO     # where the animals gone to see were last
var _near := ""                  # what the button that goes closer last said
var _told_skip := false


func setup(main_node: Node) -> void:
	main = main_node
	name = "Travel"


# --- Where to -------------------------------------------------------------------------------------

# A settlement: the whole of it, among its fields.
func to_town(g: Dictionary, keep_view := true) -> void:
	if g.is_empty():
		return
	var id := int(g["id"])
	_go(_site(id, g["direction"]), clampf(town_km(g) * 6.0, 3.0, 7.0), {"group": id, "name": GameShell.name_of(g)}, _site.bind(id, g["direction"]), keep_view)


# Nearer to a settlement: until its homes fill the view and then, asked again, down to its streets.
# Explicitly exits a thematic map back to True colour so ground exploration is seamless.
func closer_to_town(g: Dictionary) -> void:
	if g.is_empty():
		return
	if main.is_thematic():
		main.set_overlay(0)
	var id := int(g["id"])
	_go(_site(id, g["direction"]), STREET_KM if nearness(g) > 0 else _homes_km(g), {"group": id, "name": GameShell.name_of(g)}, _site.bind(id, g["direction"]), true, true)


# Nearer to open land, by the same two steps.
func closer_to_land(direction: Vector3, words: String) -> void:
	if main.is_thematic():
		main.set_overlay(0)
	var there := direction.normalized()
	_go(there, STREET_KM if nearness_to_land(there) > 0 else LAND_KM, {"direction": there, "name": words}, Callable(), true, true)


# A crossing of a river, over its water as drawn. `direction` is its district's middle.
func to_crossing(direction: Vector3, words: String) -> void:
	_go(_over_water(direction), BRIDGE_KM, {"direction": direction, "name": words, "where": _over_water.bind(direction)}, _over_water.bind(direction))


# A stretch of country: the valley an event happened in, a battlefield.
func to_land(direction: Vector3, words := "", km := DISTRICT_KM) -> void:
	_go(direction.normalized(), km, {"direction": direction.normalized(), "name": words if words != "" else _country(direction)})


# The nearest animals of a kind to `near`, or those a place keeps (`group`), and stays with the herd as it
# moves. False where there are none in the lands anyone knows.
func to_animals(species: int, near: Vector3, group: int, words: String) -> bool:
	var at := Vector3.ZERO
	if group >= 0:
		var g: Dictionary = main.sim.get_group(group)
		if not g.is_empty():
			at = _site(group, g["direction"])
	else:
		var places: PackedVector3Array = main.sim.wildlife_near(species, near.normalized(), 400)
		main.wildlife.begin()
		var looked := 0
		for there in places:
			if main.locked() and not main.sim.knows_place(there):
				continue
			looked += 1
			if looked > 24:
				break   # a moment is as long as a press of a button may take
			var spot: Vector3 = main.sim.wildlife_spot(species, there, CameraRig.exaggeration_at(HERD_KM / _planet_km()))
			if spot != Vector3.ZERO and (not main.locked() or main.sim.knows_place(spot)):
				at = spot
				break
	if at == Vector3.ZERO:
		return false
	var kg := float(main.sim.wildlife_info(species).get("kg", 100.0))
	_herd_at = at
	_go(at, HERD_KM, {"direction": at, "name": words}, _herd.bind(species, group))
	main.rig.narrow_to(clampf(5.0 / pow(maxf(kg, 0.5), 0.2), 1.5, 5.0))   # an ox fills as much of the view as a hare
	return true


# Where the herd gone to see is now; where it should be until its animals are drawn.
func _herd(species: int, group: int) -> Vector3:
	var best := INF
	var there := _herd_at
	for h: Dictionary in main.sim.wildlife_shown():
		var off := (h["direction"] as Vector3).angle_to(_herd_at) * _planet_km()
		if int(h["index"]) == species and int(h["group"]) == group and off < best and off < 3.0:
			best = off
			there = h["direction"]
	_herd_at = there
	return there


# An entry of the record, or one like it (`kind`, `direction`, and a `bridge` where one was built).
func to_record(e: Dictionary) -> void:
	var there: Vector3 = e["direction"]
	if e.has("bridge"):
		to_crossing(e["bridge"], "The bridge")
	elif int(e.get("kind", -1)) in LAND_KINDS:
		to_land(there)
	else:
		to(there)


# A place given only as a direction: the settlement whose district it is, the bridge there, or that country.
func to(direction: Vector3) -> void:
	if direction == Vector3.ZERO:
		return
	var there := direction.normalized()
	var g := town_at(there)
	if not g.is_empty():
		to_town(g)
	elif main.sim.get_river_crossings().any(func(c): return int(c["kind"]) == 2 and (c["dir"] as Vector3).distance_squared_to(there) < 1e-11):
		to_crossing(there, "The bridge")
	else:
		to_land(there)


# Over to a spot at the height the player has, or as low as the land's view.
func over(direction: Vector3, d := -1.0) -> void:
	var cur_d: float = main.flat_map.destination_dist() if main.flat_map_active() else main.rig._target_dist
	var floor_d: float = main.rig.min_dist_at(direction)
	_go(direction.normalized(), (d if d > 0.0 else clampf(cur_d, floor_d, maxf(HIGHEST, floor_d))) * _planet_km(), {}, Callable(), false)


# Exactly the spot clicked, at the height the player has.
func centre(direction: Vector3) -> void:
	var cur_d: float = main.flat_map.destination_dist() if main.flat_map_active() else main.rig._target_dist
	_go(direction.normalized(), cur_d * _planet_km(), {}, Callable(), false, false, 0.6)


# --- What is there ----------------------------------------------------------------------------------

# How far a settlement's homes reach from its middle: about 5.5 m a side for each root of a person
# (0.8 km out for 22,000 people).
static func town_km(g: Dictionary) -> float:
	return 0.0055 * sqrt(maxf(float(g.get("population", 0.0)), 1.0))


static func _homes_km(g: Dictionary) -> float:
	if g.get("home", 0) in [PlacesView.Home.BAND, PlacesView.Home.CAMP]:
		return 0.14
	return clampf(town_km(g) * 2.0, 0.8, 2.5)


# The settlement whose district has its middle here, the largest if there are several; {} for none.
func town_at(there: Vector3) -> Dictionary:
	var best := {}
	for g in main.groups():
		if (g["direction"] as Vector3).distance_squared_to(there) < 1e-11 and (best.is_empty() or float(g["population"]) > float(best["population"])):
			best = g
	return best


# How near the view stands to a settlement: 0 above it, 1 as near as Look closer first goes, 2 in its streets.
func nearness(g: Dictionary) -> int:
	return 0 if g.is_empty() else _nearness(_site(int(g["id"]), g["direction"]), _homes_km(g))


func nearness_to_land(direction: Vector3) -> int:
	return _nearness(direction.normalized(), LAND_KM)


# What the button that goes closer says, and whether there is any closer for it to go: {text, off, tip}.
# "At" is said only of a view that has come to rest there.
func closer_to_town_says(g: Dictionary) -> Dictionary:
	return _closer_says(nearness(g), _homes_km(g) if not g.is_empty() else LAND_KM, "street level", "its homes")


func closer_to_land_says(direction: Vector3) -> Dictionary:
	return _closer_says(nearness_to_land(direction), LAND_KM, "ground level", "the land here")


func _closer_says(near: int, first_km: float, level: String, what: String) -> Dictionary:
	if near == 0:
		return {"text": "Look closer", "off": false, "tip": "Flies to %s from the middle, where %s fill the view." % [_far(first_km), what] if what != "the land here"
			else "Flies to %s from the land here." % _far(first_km)}
	if near == 1:
		return {"text": "Down to " + level, "off": false, "tip": "Flies down to %s away." % _far(STREET_KM)}
	if main.rig.flying():
		return {"text": "Going down...", "off": true, "tip": Controls.text("On the way to %s. {arrive} arrives at once." % level)}
	return {"text": "At " + level, "off": true,
		"tip": "The view is %s away. The wheel goes on closer, to %s." % [_far(maxf(_going_km(), CameraRig.MIN_DIST * _planet_km())), _far(CameraRig.MIN_DIST * _planet_km())]}


static func _far(km: float) -> String:
	return "%d m" % roundi(km * 1000.0) if km < 1.0 else "%s km" % String.num(km, 1).trim_suffix(".0")


func _nearness(there: Vector3, first_km: float) -> int:
	if not at_place(there) or _going_km() > first_km * 1.15:
		return 0
	return 2 if _going_km() < STREET_KM * 1.15 else 1


# Whether the view looks at a place, or is on its way there.
func at_place(there: Vector3) -> bool:
	if main.flat_map_active():
		return main.flat_map.destination_dir().angle_to(there) * _planet_km() < maxf(0.15, _going_km() * 0.25)
	var rig: CameraRig = main.rig
	return rig.destination().angle_to(there) * _planet_km() < maxf(0.15, _going_km() * 0.25)


func _going_km() -> float:
	if main.flat_map_active():
		return main.flat_map.destination_dist() * _planet_km()
	return main.rig.destination_dist() * _planet_km()


func _site(id: int, district: Vector3) -> Vector3:
	return (main.society_view.village_sites.get(id, district) as Vector3).normalized() if main.sim.get_group(id).is_empty() \
		else main.society_view.visit_site(main.sim.get_group(id)).normalized()


# The middle of the river in a district; its own middle until the river there is drawn.
func _over_water(district: Vector3) -> Vector3:
	var hit: Array = main.sim.river_nearest(district)
	var middle: Vector3 = hit[2]
	return middle.normalized() if int(hit[4]) >= 0 and middle.angle_to(district) * _planet_km() < 25.0 else district.normalized()


func _country(direction: Vector3) -> String:
	return Game.sentence(String(main.sim.resource_site(direction, 0).get("place", "")))


func _planet_km() -> float:
	return maxf(float(main.state.get("params", {}).get("radius_km", 6371.0)), 1.0)


# --- The way there -----------------------------------------------------------------------------------

# keep_view: Back puts the view here now. never_out: a nearer view of the same place stays as near.
func _go(there: Vector3, km: float, what: Dictionary, where := Callable(), keep_view := true, never_out := false, seconds := -1.0) -> void:
	if there == Vector3.ZERO:
		return
	var shell: GameShell = main.ui.shell
	if keep_view:
		shell.keep_view()
	mark = what
	var d := km / _planet_km()
	if main.locked() and not what.is_empty() and not (main.region_view.build(main.state) and main.sim.knows_place(there)):
		d = maxf(d, FROM_ORBIT)   # no one the player knows has been there
	if never_out and main.rig.destination().angle_to(there) < d:
		d = minf(d, main.rig.destination_dist())
	var rig: CameraRig = main.rig
	var min_d := rig.min_dist_at(there)
	d = clampf(d, min_d, CameraRig.MAX_DIST)
	if main.flat_map_active():
		main.flat_map.fly_to(there, d)
		shell._sync_back()
		_where = where
		_checked_ms = 0
		return
	if rig.flying() and rig.held and rig.destination().angle_to(there) * _planet_km() < 0.02 and absf(rig.destination_dist() / d - 1.0) < 0.02:
		rig.arrive()   # asked for the same place again on the way there: enough of the flight
	else:
		rig.fly_to(there, d, seconds, shell.clear_side())
		shell._sync_back()   # Back now returns a view as well
	main.rig.held = true
	_where = where
	_checked_ms = 0
	if not _told and not what.is_empty():
		_told = true
		main.ui.flash("The wheel stays with %s now. Drag the land to let go." % (what["name"] if what["name"] != "" else "this place"))
	elif rig.flying() and rig.flight_seconds() > LONG_S:
		tell_skip()


# Once: how the rest of a long flight is skipped.
func tell_skip() -> void:
	if not _told_skip:
		_told_skip = true
		main.ui.flash(Controls.text("{arrive} skips the rest of a flight"))


func forget() -> void:
	mark = {}
	_where = Callable()


func _process(_delta: float) -> void:
	var rig: CameraRig = main.rig
	if rig == null or main.ui == null or not main.locked():
		return
	var shell: GameShell = main.ui.shell
	if rig.held:
		rig.side_goal = shell.clear_side()
	if Time.get_ticks_msec() - _checked_ms < CHECK_MS:
		return
	_checked_ms = Time.get_ticks_msec()
	if shell.showing() in ["place", "land"]:
		var id := int(shell.about().get("group", -1))
		var near := String((closer_to_town_says(main.sim.get_group(id)) if id >= 0 else closer_to_land_says(shell.about()["direction"]))["text"])
		if near != _near:
			_near = near
			shell.refresh_page()
	if not rig.held:   # let go: what the page on view is about keeps its own ring
		forget()
		return
	if not _where.is_valid():
		return
	var there: Vector3 = _where.call()
	if rig.destination().angle_to(there) * _planet_km() > 0.001:
		rig.recentre(there)
