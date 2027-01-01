# Flies the player's journeys through a save and measures every frame of them: how far the eye stands
# above the land, how clear the line of sight to the place is, and any jump or sudden stop.
#   Godot --path game --fixed-fps 60 -- --journey-probe=<dir> --save=<path> [--towns=6] [--only=grab,camp,visits,streets,slopes,back,g,ages,cost] [--film]
# Writes <dir>/frames.csv and prints a line for each leg. With --film (a window), also a JPG for every
# second frame and a still where each leg ends. Reads a copy of the save's bytes and never writes to it.
extends RefCounted

const VIEW_EVERY := 2

var main: Node
var out := ""
var film := false
var _csv: FileAccess
var _frame := 0
var _legs := []


func run(main_node: Node, opts: Dictionary) -> int:
	main = main_node
	out = String(opts["journey-probe"])
	film = opts.has("film")
	DirAccess.make_dir_recursive_absolute(out)
	if DisplayServer.get_name() == "headless":
		main.get_tree().root.size = Vector2i(1920, 1080)
	if not await main._automation._load_still(String(opts["save"])):
		return 1
	main.name_dialog.hide()
	main.name_dialog.is_open = false
	_csv = FileAccess.open(out.path_join("frames.csv"), FileAccess.WRITE)
	_csv.store_line("leg,frame,flying,dist_m,eye_m,edge_m,sight_m,tilt,heading,move_share,turn_deg,zoom_log,label")
	var only: PackedStringArray = String(opts.get("only", "visits,streets,slopes,back,g,ages")).split(",")
	var towns := _towns(int(opts.get("towns", "6")))
	print("probe: %d places, year %.0f" % [main.groups().size(), float(main.state["era_years"])])
	for g in towns:
		print("probe: town %d %s, %d people, ground rises %.0f m a km (as drawn)" % [int(g["id"]), GameShell.name_of(g), int(g["population"]), _grade(g)])
	if "grab" in only:
		for lat: float in [0.0, 86.0, -86.0]:
			for distance: float in [1.5, 0.35]:
				await _grab(lat, distance)
	if "camp" in only:
		await _streets(towns[0], 1)
	if "visits" in only:
		await _interrupted(towns[0])
	if "streets" in only:
		for g in towns:
			await _streets(g)
	if "slopes" in only:
		await _slopes(towns[0])
	if "back" in only:
		await _back(towns[0], towns[-1])
	if "ages" in only:
		_ages()
	if "cost" in only:
		var there: Vector3 = main.society_view.village_site(towns[0]).normalized()
		main.rig.frame(there, 0.00005, 0.3)
		main.region_view.ensure_ready_sync()
		main.rig.held = true
		await _frames(20)
		for moving in [false, true]:
			var began_us := Time.get_ticks_usec()
			for i in 2000:
				if moving:
					main.rig.heading += 0.001
					main.rig._t = CameraRig._drotate(main.rig._t, PackedFloat64Array([0.0, 1.0, 0.0]), 1e-7)
				main.rig._apply(0.016)
			print("probe: the camera's own work, %s: %.1f us a frame" % ["moving" if moving else "at rest", (Time.get_ticks_usec() - began_us) / 2000.0])
	if "g" in only:
		await _planet(towns[0])
	_csv.close()
	return 0


# --- The journeys -----------------------------------------------------------------------------------

# From a page of the report to a town, and before it is reached, off to its animals; then back.
func _interrupted(g: Dictionary) -> void:
	var shell: GameShell = main.ui.shell
	var away: Vector3 = main.society_view.village_site(g).normalized()
	main.rig.frame(away.rotated(away.cross(Vector3.UP).normalized(), 0.12).normalized(), 0.09, 0.7)
	shell.open("generations", {}, "new")
	await _frames(30)
	var began := shell.pose()
	for share: float in ([0.5] if film else [0.15, 0.5, 0.85]):
		shell.visit_change({"group": int(g["id"]), "direction": g["direction"], "title": "What changed", "text": ""})
		await _leg("visit to %d%%" % int(share * 100.0), func(): return not main.rig.flying() or float(main.rig._fly["t"]) >= share * float(main.rig._fly["T"]), 6.0)
		var kind := _kind_near(g["direction"])
		shell.open("animal", {"species": kind, "people": -1, "group": -1, "near": g["direction"]})
		var went: bool = main.travel.to_animals(kind, g["direction"], -1, "them")
		await _leg("animals after %d%% (%s, %s)" % [int(share * 100.0), main.sim.wildlife_info(kind)["plural"], "found" if went else "none"], _arrived, 12.0)
		await _leg("resting with them", Callable(), 1.5)
		for i in 5:
			if shell.showing() == "generations" and not shell._view_to_return_to():
				break
			shell.back()
			await _leg("back %d" % (i + 1), _arrived if i % 2 == 0 else func(): return main.rig.flying() and float(main.rig._fly["t"]) > 0.4, 6.0)
		await _leg("home again", _arrived, 6.0)
		_same("after an interrupted visit and Back", began, shell.pose())


# Matched screen-space input, including a meridian crossing in each hemisphere.
func _grab(lat: float, distance: float) -> void:
	var rig: CameraRig = main.rig
	rig.frame(Vector3.BACK.rotated(Vector3.LEFT, deg_to_rad(lat)), distance, 0.0)
	var button := InputEventMouseButton.new()
	button.position = main.get_viewport().get_visible_rect().size * 0.5
	button.button_index = MOUSE_BUTTON_RIGHT
	button.pressed = true
	main.get_viewport().push_input(button, true)
	var motion := InputEventMouseMotion.new()
	motion.position = button.position
	for i in 60:
		motion.relative = Vector2(0, -6 if lat < 0 else 6) if i < 30 else Vector2(5, 0)
		motion.position += motion.relative
		main.get_viewport().push_input(motion, true)
		await main.get_tree().process_frame
		_frame += 1
		if film and _frame % VIEW_EVERY == 0:
			await RenderingServer.frame_post_draw
			main.get_viewport().get_texture().get_image().save_jpg(out.path_join("f%05d.jpg" % (_frame / VIEW_EVERY)), 0.85)
	button.pressed = false
	button.position = motion.position
	main.get_viewport().push_input(button, true)
	print("probe: grab ", lat, " at ", distance, " ends ", rig.target, " up ", rig.camera.global_basis.y)


# Visit a town and take both steps down from its page, repeating from each side.
func _streets(g: Dictionary, turns := 4) -> void:
	var shell: GameShell = main.ui.shell
	var at: Vector3 = main.society_view.village_site(g).normalized()
	for turn in turns:
		main.rig.frame(at, 0.02, turn * PI * 0.5)
		shell.open("generations", {}, "new")
		shell.open_place(int(g["id"]), true)
		await _leg("%s from %d: the visit" % [GameShell.name_of(g), turn * 90], _arrived, 8.0)
		for step in 2:
			main.travel.closer_to_town(g)
			await _leg("%s from %d: closer %d" % [GameShell.name_of(g), turn * 90, step + 1], _arrived, 8.0)
		var site := shell.site_of(g)
		var pixel := main.rig.screen_point(site) as Vector2
		var hit: Dictionary = main.society_view.hover_info(pixel)
		print("probe: group %d shelter %s, aim error %.1f m, pixel %s, picked %d" % [g.id,
			main.society_view.places.shelter_drawn(g.id), main.rig.target.angle_to(site) * _m(), pixel, hit.get("group", -1)])
		await _leg("%s from %d: standing" % [GameShell.name_of(g), turn * 90], Callable(), 1.0)


# The steepest land within a day or two of a town, come to from four sides, by the land page's button and
# then the wheel, as low as it goes, with the view tilted toward the horizon.
func _slopes(g: Dictionary) -> void:
	var at: Vector3 = main.society_view.village_site(g).normalized()
	var spots := []
	var f := RegionView.frame_at(at)
	for i in 1200:
		var far := (3.0 + 77.0 * fposmod(i * 0.618034, 1.0)) * 1000.0 / _m()
		var a := i * 2.39996
		var there := (at + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * far).normalized()
		if float((main.sim.drawn_heights(PackedVector3Array([there])) as PackedFloat32Array)[0]) > 5.0:
			spots.append([_grade_at(there), there])
	spots.sort_custom(func(a, b): return a[0] > b[0])
	for n in 3:
		var there: Vector3 = spots[n * 25][1]
		for turn in 4:
			var from := "slope %d (%.0f m a km) from %d" % [n + 1, spots[n * 25][0], turn * 90]
			main.rig.frame(there, 0.01, turn * PI * 0.5)
			main.region_view.ensure_ready_sync()
			for step in 2:
				main.travel.closer_to_land(there, "a slope")
				await _leg("%s: closer %d" % [from, step + 1], _arrived, 8.0)
			main.rig.tilt_bias = deg_to_rad(-20.0)
			await _leg("%s: tilted low" % from, Callable(), 0.6)
			for i in 6:
				main.rig.zoom(1.0)
			await _leg("%s: the wheel, all the way" % from, Callable(), 1.2)


# A way back broken off by another visit, which must not be turned or tilted by what it left behind.
func _back(a: Dictionary, b: Dictionary) -> void:
	var shell: GameShell = main.ui.shell
	shell.open("generations", {}, "new")
	var at: Vector3 = main.society_view.village_site(a).normalized()
	main.rig.frame(at, 0.012, 2.4, deg_to_rad(60.0))
	shell.open_place(int(b["id"]), true)
	await _leg("to the other town", _arrived, 8.0)
	main.rig.heading = 0.0
	shell.back()
	await _leg("back, for a moment", Callable(), 0.2)
	main.rig.drag(Vector2(2, 0))
	var h: float = main.rig.heading
	var t: float = main.rig.tilt_bias
	await _leg("taken in hand", Callable(), 1.0)
	print("probe: a return the player broke off went on turning %.1f degrees and tilting %.1f" % [
		absf(rad_to_deg(angle_difference(h, main.rig.heading))), absf(rad_to_deg(main.rig.tilt_bias - t))])


func _planet(g: Dictionary) -> void:
	var at: Vector3 = main.society_view.village_site(g).normalized()
	main.ui.shell.close()
	main.rig.frame(at, 0.003, 1.1, deg_to_rad(40.0))
	var began: Dictionary = main.ui.shell.pose()
	main.toggle_region_view()
	await _leg("G: out", _arrived, 8.0)
	main.toggle_region_view()
	await _leg("G: down", _arrived, 8.0)
	_same("after G and G", began, main.ui.shell.pose())
	main.rig.frame(at, 0.003, 1.1, deg_to_rad(40.0))
	main.toggle_region_view()
	await _leg("G: begun", Callable(), 0.25)
	main.toggle_region_view()
	await _leg("G again at once", _arrived, 8.0)
	print("probe: G twice at once ends %.4f radii off (%s)" % [main.rig.dist, "out" if main.rig.dist > 0.3 else "over the land"])


# --- Measuring --------------------------------------------------------------------------------------

func _arrived() -> bool:
	return not main.rig.flying() and absf(main.rig.dist / main.rig._target_dist - 1.0) < 0.002


func _leg(what: String, until: Callable, limit: float) -> void:
	var rig: CameraRig = main.rig
	var t := 0.0
	var was := {}
	var low := INF
	var seen := INF
	var edge := INF
	var move := 0.0
	var jerk := 0.0
	var turn := 0.0
	var last := Vector3.INF
	while t < limit:
		await main.get_tree().process_frame
		t += 1.0 / 60.0
		_frame += 1
		var eye := rig.eye()
		var high := (eye.length() - rig.surface_at(eye.normalized()).length()) * _m()
		var sight := _sight(eye)
		var now := {"at": eye, "dist": rig.dist, "heading": rig.heading}
		var share := 0.0
		var turned := 0.0
		var zoomed := 0.0
		if not was.is_empty():
			var step: Vector3 = (eye - (was["at"] as Vector3)) / rig.dist
			share = step.length()
			turned = rad_to_deg(angle_difference(float(was["heading"]), rig.heading))
			zoomed = log(rig.dist / float(was["dist"]))
			if last != Vector3.INF:
				jerk = maxf(jerk, (step - last).length())
			last = step
		was = now
		low = minf(low, high)
		seen = minf(seen, sight)
		var near_edge := _edge(eye)
		edge = minf(edge, near_edge)
		move = maxf(move, share)
		turn = maxf(turn, absf(turned))
		_csv.store_line("%s,%d,%s,%.1f,%.1f,%.1f,%.1f,%.2f,%.2f,%.5f,%.4f,%.5f,%s" % [what.replace(",", ";"), _frame, rig.flying(), rig.dist * _m(), high, near_edge, sight,
			rad_to_deg(rig.tilt), rad_to_deg(rig.heading), share, turned, zoomed, _label()])
		if film and _frame % VIEW_EVERY == 0:
			await RenderingServer.frame_post_draw
			main.get_viewport().get_texture().get_image().save_jpg(out.path_join("f%05d.jpg" % (_frame / VIEW_EVERY)), 0.85)
		if until.is_valid() and until.call():
			break
	var line := "probe: %-52s %4.1f s %8.0f m  eye %6.0f  edge %6.0f  sight %6.0f, at rest %6.0f  step %.3f jump %.3f  [%s]" % [
		what, t, rig.dist * _m(), low, edge, seen, _sight(rig.eye()), move, jerk, _label()]
	print(line)
	if film:
		await RenderingServer.frame_post_draw
		main.get_viewport().get_texture().get_image().save_jpg(out.path_join("end_%02d_%s.jpg" % [_legs.size(), what.validate_filename().replace(" ", "_").replace("%", "")]), 0.92)
	_legs.append(what)


# The least height of the line of sight over the land between the eye and the place (metres): below
# nothing, a hill hides the place. The last fifth is left out, where the line comes down to it.
func _sight(eye: Vector3) -> float:
	var rig: CameraRig = main.rig
	if rig.dist > 0.03:
		return 9999.0
	var to := rig.standing()
	var dirs := PackedVector3Array()
	for i in 12:
		dirs.append(eye.lerp(to, i / 12.0 * 0.8).normalized())
	var land := rig._surface_at_all(dirs)
	var least := INF
	for i in 12:
		least = minf(least, eye.lerp(to, i / 12.0 * 0.8).length() - land[i].length())
	return least * _m()


# The least height of the near plane's lower edge over the land (metres): below nothing, the land is cut open.
func _edge(eye: Vector3) -> float:
	var rig: CameraRig = main.rig
	if rig.dist > 0.03:
		return 9999.0
	var cam := rig.camera
	var size := cam.get_viewport().get_visible_rect().size
	var high := cam.near * tan(deg_to_rad(cam.fov) * 0.5)
	var points := PackedVector3Array()
	for x: float in [-1.0, 0.0, 1.0]:
		points.append(eye + cam.global_basis * Vector3(x * high * size.x / size.y, -high, -cam.near))
	var dirs := PackedVector3Array()
	for p in points:
		dirs.append(p.normalized())
	var land := rig._surface_at_all(dirs)
	var least := INF
	for i in 3:
		least = minf(least, points[i].length() - land[i].length())
	return least * _m()


# The Age of Life's flights, laid out over this world and measured without flying them: how far the
# camera leans, how fast it turns and how suddenly, how often it turns back, and how far the place
# looked at runs past where it is going.
func _ages() -> void:
	var chapters: Array = main.state.get("eon", {}).get("chapters", [])
	var pose := {"at": CameraRig._dnorm(CameraRig._dvec(-(chapters[0]["place"] as Vector3))), "dist": 1.6, "heading": 0.4, "tilt": deg_to_rad(80.0), "roll": 0.0}
	var file := FileAccess.open(out.path_join("ages.csv"), FileAccess.WRITE)
	file.store_line("flight,t,lat,lon,dist_km,heading,turn_deg_s,tilt,roll,step")
	for i in chapters.size():
		if i > 0:
			var round_ := LifePassages.round_to(chapters[i], pose, main)
			var f: LifeFlight = round_["flight"]
			_measure("%d round" % i, f, minf(float(round_["leave"]), f.seconds), file)
			pose = f.pose(float(round_["leave"]))
		var down := LifePassages.down_to(main, chapters[i], chapters[i - 1] if i > 0 else {}, pose, float(chapters[i]["years"]) / 1e6)
		_measure("%d down" % i, down["flight"], float(down["close"]) if float(down["close"]) > 0.0 else (down["flight"] as LifeFlight).seconds, file)
		if float(down["close_to"]) < 1e6 and float(down["close"]) > 0.0:
			_measure("%d after" % i, down["flight"], (down["flight"] as LifeFlight).seconds, file, float(down["close_to"]))
		pose = (down["flight"] as LifeFlight).pose((down["flight"] as LifeFlight).seconds)
	file.close()


func _measure(what: String, f: LifeFlight, to: float, file: FileAccess, from := 0.0) -> void:
	var roll := 0.0
	var roll_rate := 0.0
	var turn := 0.0
	var turn_change := 0.0
	var turned := 0.0
	var backs := 0
	var side := 0
	var low := INF
	var step_change := 0.0
	var was_turn := 0.0
	var dt := 1.0 / f.hz
	var i0 := int(from * f.hz)
	var last := Vector3.INF
	for i in range(i0 + 1, mini(int(to * f.hz), f.samples() - 1)):
		var rate := rad_to_deg(f._heading[i] - f._heading[i - 1]) / dt
		var step := Vector3(f._at[i * 3] - f._at[i * 3 - 3], f._at[i * 3 + 1] - f._at[i * 3 - 2], f._at[i * 3 + 2] - f._at[i * 3 - 1]) / dt / f._dist[i]
		roll = maxf(roll, absf(rad_to_deg(f._roll[i])))
		roll_rate = maxf(roll_rate, absf(rad_to_deg(f._roll[i] - f._roll[i - 1])) / dt)
		turn = maxf(turn, absf(rate))
		turned += absf(rate) * dt
		if i > i0 + 1:
			turn_change = maxf(turn_change, absf(rate - was_turn) / dt)
			step_change = maxf(step_change, (step - last).length() / dt)
		if absf(rate) > 4.0 and int(signf(rate)) != side:
			backs += 1 if side != 0 else 0
			side = int(signf(rate))
		was_turn = rate
		last = step
		if f._dist[i] < 0.03:
			low = minf(low, f.height_of_eye(main, i) * _m())
		var ll := CameraRig._lat_lon(PackedFloat64Array([f._at[i * 3], f._at[i * 3 + 1], f._at[i * 3 + 2]]))
		file.store_line("%s,%.3f,%.4f,%.4f,%.3f,%.2f,%.2f,%.2f,%.2f,%.4f" % [what, i * dt, ll[0], ll[1], f._dist[i] * _m() / 1000.0, rad_to_deg(f._heading[i]), rate, rad_to_deg(f._tilt[i]), rad_to_deg(f._roll[i]), step.length()])
	print("ages: %-8s kind %s  %5.1f s  roll %5.1f deg at %5.1f deg/s  turns %6.1f deg/s, change %7.1f deg/s2, %6.1f deg in all, back %d times  pace change %.2f  eye %s m" % [what,
		"", to - from, roll, roll_rate, turn, turn_change, turned, backs, step_change, "%.0f" % low if low < INF else "-"])


func _label() -> String:
	for b in main.ui.shell._foot_row.get_children():
		if b is Button and not b.is_queued_for_deletion() and not (b as Button).text.contains("follow") and not (b as Button).text.contains("Follow"):
			return (b as Button).text + (" (off)" if (b as Button).disabled else "")
	return "-"


func _same(when: String, a: Dictionary, b: Dictionary) -> void:
	print("probe: %s the view is %.2f km, x%.2f in distance and %.1f degrees from where it was" % [when,
		(a["at"] as Vector3).angle_to(b["at"]) * _m() / 1000.0, float(b["dist"]) / float(a["dist"]), rad_to_deg(absf(angle_difference(float(a["heading"]), float(b["heading"]))))])


func _m() -> float:
	return float(main.state["params"]["radius_km"]) * 1000.0


# Towns to try: Ollauto first where there is one, then from the steepest ground to the flattest.
func _towns(n: int) -> Array:
	var all: Array = main.groups().filter(func(g): return float(g["population"]) > 60.0)
	if all.is_empty():
		all = main.groups()   # the first camps
	main.rig.frame(all[0]["direction"], 0.02, 0.0)
	await_ground()
	var graded := all.map(func(g): return [_grade(g), g])
	graded.sort_custom(func(a, b): return a[0] > b[0])
	var out_ := []
	for g in all:
		if GameShell.name_of(g).to_lower().contains("ollauto"):
			out_.append(g)
	for i in n:
		var g: Dictionary = graded[int(round(float(i) / maxi(n - 1, 1) * (graded.size() - 1)))][1]
		if not g in out_:
			out_.append(g)
	return out_


func await_ground() -> void:
	main.region_view.ensure_ready_sync()


# How steep the drawn land is round a town (metres a kilometre).
func _grade(g: Dictionary) -> float:
	return _grade_at(main.society_view.village_site(g).normalized())


func _grade_at(at: Vector3) -> float:
	var f := RegionView.frame_at(at)
	var dirs := PackedVector3Array()
	for i in 12:
		dirs.append((at + ((f[1] as Vector3) * cos(i * TAU / 12.0) + (f[2] as Vector3) * sin(i * TAU / 12.0)) * 400.0 / _m()).normalized())
	var h := main.sim.drawn_heights(dirs) as PackedFloat32Array
	var here: float = (main.sim.drawn_heights(PackedVector3Array([at])) as PackedFloat32Array)[0]
	var most := 0.0
	for v in h:
		most = maxf(most, absf(v - here))
	return most / 0.4 * RegionView.EXAGGERATION


# The red slinkers where they live; else the first land animal there.
func _kind_near(at: Vector3) -> int:
	var first := -1
	for a: Dictionary in main.sim.wildlife_at(at):
		var info: Dictionary = main.sim.wildlife_info(int(a["index"]))
		if String(info["plural"]) == "red slinkers":
			return int(a["index"])
		if first < 0 and int(info["medium"]) == 0:
			first = int(a["index"])
	return first


func _frames(n: int) -> void:
	for i in n:
		await main.get_tree().process_frame
