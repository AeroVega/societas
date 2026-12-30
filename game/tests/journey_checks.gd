# The camera's journeys, for flow_test.gd: visits broken off and asked for again, the way back, the
# planet and back (G), and what the buttons say of them.
extends RefCounted

var flow: Object
var main: Node


func run(test: Object, main_node: Node, home: Dictionary) -> void:
	flow = test
	main = main_node
	var rig: CameraRig = main.rig
	var shell: GameShell = main.ui.shell
	var at: Vector3 = main.society_view.village_site(home).normalized()
	var away := at.rotated(at.cross(Vector3.UP).normalized(), 0.12).normalized()
	shell.open("generations", {}, "new")
	rig.frame(away, 0.09, 0.7)
	var began := shell.pose()

	# A visit broken off for another place: no jump, no stop, nothing of the land in the lens.
	shell.open_place(int(home["id"]), true)
	flow._check(shell._back.text.ends_with("your view there"), "Back says it returns the view as well as the page")
	await _fly(0.5)
	var near_by := at.rotated(at.cross(Vector3.UP).normalized(), 0.003).normalized()
	main.travel.to_land(near_by, "nearby", 0.4)
	var worst := await _fly(1.0)
	flow._check(worst["step"] < 0.35, "a flight set off in the middle of another neither jumps nor races over the ground (%.2f of its distance a frame)" % worst["step"])
	flow._check(worst["edge"] > 0.0, "and the land never cuts into the picture (%.0f m clear)" % worst["edge"])
	flow._check(rig.target.angle_to(near_by) < 1e-6 and rig.held, "it ends at the second place")

	# Back, twice: the view before the second visit, then the page and the view from before the first.
	shell.back()
	shell.back()
	await _fly(1.0)
	flow._check(shell.showing() == "generations" and shell._same_view(began), "Back returns to the page and the view of before, visits broken off or not")

	# A return the player takes over leaves the view as it is.
	shell.open_place(int(home["id"]), true)
	await _fly(1.0)
	rig.heading = -1.5
	shell.back()
	await _fly(0.3)
	rig.drag(Vector2(2, 0))
	var heading := rig.heading
	for i in 30:
		await main.get_tree().process_frame
	flow._check(rig.heading == heading and not rig.flying(), "a return broken off by a drag stops turning the view")

	# Asked for twice, or told to: there at once.
	main.travel.to_town(home, false)
	await _fly(0.3)
	main.travel.to_town(home, false)
	flow._check(not rig.flying() and rig.target.angle_to(main.society_view.visit_site(home)) < 1e-6 and rig.held, "the same visit asked for again on the way arrives at once")
	rig.frame(away, 0.09, 0.7)
	main.travel.to_town(home, false)
	await _fly(0.2)
	var bound := rig.destination_dist()
	main.do_action("arrive")
	flow._check(not rig.flying() and absf(rig.dist / bound - 1.0) < 1e-4 and rig.target.angle_to(main.society_view.visit_site(home)) < 1e-6, "a key skips the rest of a flight")

	# What the button says is so.
	shell.open_place(int(home["id"]), false)
	main.travel.closer_to_town(home)
	await _fly(1.0)
	flow._check(main.travel.closer_to_town_says(home)["text"] == "Down to street level", "near the homes, the button offers the streets")
	main.travel.closer_to_town(home)
	flow._check(main.travel.closer_to_town_says(home)["text"] == "Going down...", "on the way it does not say it is there")
	await _fly(1.0)
	flow._check(main.travel.closer_to_town_says(home)["text"] == "At street level" and rig.dist * main.travel._planet_km() < Travel.STREET_KM * 1.15, "and there, it does")

	# G: the planet, and back to the very view.
	rig.frame(at, 0.003, 1.1, deg_to_rad(40.0))
	began = shell.pose()
	main.toggle_region_view()
	await _fly(1.0)
	flow._check(absf(rig.dist - main.PLANET_DIST) < 0.001, "G flies out to the planet")
	main.toggle_region_view()
	await _fly(1.0)
	flow._check(shell._same_view(began), "and G again returns the view it left")
	main.toggle_region_view()
	await _fly(0.2)
	main.toggle_region_view()
	await _fly(1.0)
	flow._check(shell._same_view(began), "pressed on the way, it turns round")
	_ages()


# Flies until `share` of the flight is behind: the greatest step of the eye (in distances) and the least
# height of the near plane's lower edge over the land (metres).
func _fly(share: float) -> Dictionary:
	var rig: CameraRig = main.rig
	var probe = load("res://scripts/playtest/journey_probe.gd").new()
	probe.main = main
	var out := {"step": 0.0, "edge": INF}
	var last := rig.eye()
	var end := Time.get_ticks_msec() + 15000
	while rig.flying() and float(rig._fly["t"]) < share * float(rig._fly["T"]) and Time.get_ticks_msec() < end:
		await main.get_tree().process_frame
		var took: float = maxf(main.get_process_delta_time() * 60.0, 1.0)   # a slow frame rightly goes farther
		out["step"] = maxf(out["step"], (rig.eye() - last).length() / rig.dist / took)
		out["edge"] = minf(out["edge"], probe._edge(rig.eye()))
		last = rig.eye()
	return out


# The ages' flights turn gently, and end where they are meant to.
func _ages() -> void:
	var chapters: Array = main.state.get("eon", {}).get("chapters", [])
	if chapters.is_empty():
		print("(this world has no chapters: the ages' flights are not checked)")
		return
	var pose := {"at": CameraRig._dnorm(CameraRig._dvec(-(chapters[0]["place"] as Vector3))), "dist": 1.6, "heading": 0.4, "tilt": 1.4, "roll": 0.0}
	var fastest := 0.0
	var leant := 0.0
	for i in range(1, chapters.size()):
		var down := LifePassages.down_to(main, chapters[i], chapters[i - 1], pose, float(chapters[i]["years"]) / 1e6)
		var f: LifeFlight = down["flight"]
		var to := minf(float(down["way"]) if int(chapters[i]["kind"]) == LifePassages.ROOTS else float(down["close"]), f.seconds)
		for k in range(1, int(to * f.hz)):
			var over := wrapf(atan2(f._at[k * 3], f._at[k * 3 + 2]) - atan2(f._at[k * 3 - 3], f._at[k * 3 - 1]), -PI, PI)
			fastest = maxf(fastest, absf(rad_to_deg(f._heading[k] - f._heading[k - 1] - f._at[k * 3 + 1] * over)) * f.hz)
			if int(chapters[i]["kind"]) != LifePassages.ROOTS:
				leant = maxf(leant, absf(rad_to_deg(f._roll[k])))
	flow._check(fastest < 100.0 and leant < 6.0, "the ages' flights turn and lean gently (%.0f degrees a second, %.1f degrees)" % [fastest, leant])
