# A picture of each legendary beast where it lives: from high over the land, from a few hundred metres and
# from close by, and a film of it (--film). For the bestiary and to judge the models moving; run by
#   godot --path game --resolution 1920x1080 -- --beast-shots=<dir> --save=<path> [--kinds=a,b] [--film] [--flight] [--measure]
# Animals the world does not have are set down first (SimCore.place_beast). The save on disk is not written.
extends "res://scripts/settlement_shots.gd"

# What to catch it at: its period and the moment in it (BeastView._live), how far off the close picture stands
# (body lengths), from which side (degrees from its nose) and how high (degrees).
const POSES := {
	"furrowback": [150.0, 0.30, 1.35, 38.0, 17.0], "trenchweaver": [170.0, 0.34, 1.55, 100.0, 30.0], "floewinder": [95.0, 0.33, 1.4, 68.0, 14.0],
	"veilwing": [26.0, 0.14, 5.8, 70.0, 50.0], "mirewallow": [120.0, 0.25, 2.3, 50.0, 26.0], "ornadon": [100.0, 0.65, 2.3, 76.0, 13.0],
	"gloamstrider": [1.0, 0.0, 5.2, 19.0, 16.0], "beyunga": [420.0, 0.35, 1.25, 58.0, 27.0], "rimbore": [150.0, 0.66, 1.6, 38.0, 11.0]}
const FILM_FPS := 15
const FILM_S := 6.0
const FLIGHT_S := 9.0
const ORBIT_KM := 9000.0

var _ice_spot := Vector3.ZERO
var _ice_land := Vector2.UP
var _bay_spot := Vector3.ZERO
var _bay_land := Vector2.UP


func run(main_node: Node, opts: Dictionary) -> int:
	main = main_node
	tree = main.get_tree()
	dir = String(opts["beast-shots"])
	DirAccess.make_dir_recursive_absolute(dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main._autosave.stop()
	if opts.has("graphics"):
		Game.settings["graphics"] = int(opts["graphics"])
		Game.settings_changed.emit()
	if not await _load_save(String(opts.get("save", ""))):
		return 1
	main.set_process_input(false)
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(WIDTH, HEIGHT)
	if opts.has("told"):
		return await _what_is_told()
	var kinds: PackedStringArray = String(opts.get("kinds", ",".join(BeastView.ORDER))).split(",", false)
	if "floewinder" in kinds:
		_bay_spot = _bay()
	if "rimbore" in kinds:
		_ice_spot = _ice_edge()
	for kind in kinds:
		if _living(kind).is_empty():
			main.sim.place_beast(kind, _bay_spot if kind == "floewinder" else _ice_spot if kind == "rimbore" else main.rig.target)
	var from := Time.get_ticks_msec()
	while Time.get_ticks_msec() - from < 8000 and Array(kinds).any(func(k): return _living(k).is_empty()):
		await tree.process_frame
	_hide_marks(false)
	if opts.has("charted"):      # the land and sea as they look once people know them
		main.globe.set_open_world(true)
	var missing := 0
	for kind in kinds:
		var row := _living(kind)
		if row.is_empty():
			print("BEAST %s: no country for it on this planet" % kind)
			missing += 1
		elif not await _portrait(kind, row, opts):
			missing += 1
	return 0 if missing == 0 else 3


# The record's last entry about one, traced back to where it began, as a player reads it.
func _what_is_told() -> int:
	var last := {}
	for e: Dictionary in main.sim.get_record():
		if int(e.kind) == 22:
			last = e
	if last.is_empty():
		print("BEAST nobody here tells of any")
		return 3
	main.rig.frame(last.direction, 14.0 / _planet_km(), 0.4)
	main.sun_hold = _sun_of(last.direction, [130.0, 42.0])
	await _settle(last.direction)
	main.history_panel.show_chain(int(last.id))
	for _i in 60:
		await tree.process_frame
	await _picture("told")
	return 0


# A warm bay for the floewinder's picture: water 50 to 160 m deep in the tropics, with land within
# 20 km on some sides and open sea on the others. Also sets which way the land lies (east, north).
func _bay() -> Vector3:
	var km := _planet_km()
	var best: Vector3 = main.rig.target
	var best_score := 0.0
	for half_lat in range(-48, 49):
		for half_lon in range(0, 720):
			var lat := half_lat * 0.5
			var lon := half_lon * 0.5
			var at := Vector3(cos(deg_to_rad(lat)) * cos(deg_to_rad(lon)), sin(deg_to_rad(lat)), cos(deg_to_rad(lat)) * sin(deg_to_rad(lon)))
			var high: float = main.sim.ground_height_m(at)
			if high > -50.0 or high < -160.0:     # shallower, and the fine relief drawn close up stands dry
				continue
			var cell: Dictionary = main.sim.cell_info(main.sim.cell_at(at))
			if bool(cell.get("land", true)) or float(cell.get("annual_temperature_c", -99.0)) < 25.0:
				continue
			# The land as it is drawn, coves and all: the middle and the water about the animal, then twelve ways out.
			var f := RegionView.frame_at(at)
			var dirs := PackedVector3Array([at])
			for out: float in [0.4, 1.2, 4.0, 9.0, 18.0]:
				for i in 12:
					var way := Vector2(sin(TAU * i / 12.0), cos(TAU * i / 12.0))
					dirs.append((at + ((f[2] as Vector3) * way.x + (f[1] as Vector3) * way.y) * (out / km)).normalized())
			var drawn: PackedFloat32Array = main.sim.land_samples(at, 20.0, dirs, main.globe.exaggeration_now)[1]
			var wet := true
			for i in 25:
				wet = wet and drawn[i] < -30.0
			if not wet:
				continue
			var land := Vector2.ZERO
			var sides := 0
			var peak := 0.0
			for i in 12:
				var top := maxf(drawn[25 + i], maxf(drawn[37 + i], drawn[49 + i]))
				if top > 10.0:
					sides += 1
					land += Vector2(sin(TAU * i / 12.0), cos(TAU * i / 12.0)) * top
					peak = maxf(peak, top)
			var score := minf(peak, 600.0) + 80.0 * sides
			if sides >= 2 and sides <= 6 and score > best_score:
				best_score = score
				best = at
				_bay_land = land.normalized()
	print("BEAST bay: %s, score %.0f" % [str(CameraRig.lat_lon_of(best)), best_score])
	return best


# Moves the drawn animal to a chosen spot, turned so that a camera `off` from its nose looks toward the land.
func _move_to(a: Dictionary, spot: Vector3, land: Vector2, off: float) -> void:
	var f := RegionView.frame_at(spot)
	a.dir = f[0]
	a.north = f[1]
	a.east = f[2]
	(a.node as Node3D).transform = Transform3D(Basis(a.east, a.dir, -(a.north as Vector3)).scaled_local(Vector3.ONE * float(a.metre)), (a.dir as Vector3) * float(a.radius))
	var nose := atan2(land.x, land.y) - PI - off
	var want := Vector2(sin(nose), cos(nose))
	var best := -2.0
	for i in 720:
		var walked: float = TAU * float(a.k.loop) * i / 720.0
		var step: Vector2 = main.beast_view._path(a, walked + 2.0) - main.beast_view._path(a, walked)
		if step.normalized().dot(want) > best:
			best = step.normalized().dot(want)
			a.walked = walked
	main.rig.frame(a.dir, 0.2 / _planet_km(), 0.4)


# Frozen sea for the rimbore's picture: deep enough for it, about as cold as the country it keeps to, and
# with high ground within 20 km to stand on the horizon. Also sets which way that lies.
func _ice_edge() -> Vector3:
	var km := _planet_km()
	var best: Vector3 = main.rig.target
	var best_score := -1.0
	for half_lat in range(-85, 86):
		for half_lon in range(0, 360):
			var lat := half_lat * 1.0
			var lon := half_lon * 1.0
			var at := Vector3(cos(deg_to_rad(lat)) * cos(deg_to_rad(lon)), sin(deg_to_rad(lat)), cos(deg_to_rad(lat)) * sin(deg_to_rad(lon)))
			var high: float = main.sim.ground_height_m(at)
			if high > -60.0 or high < -900.0:
				continue
			var cell: Dictionary = main.sim.cell_info(main.sim.cell_at(at))
			var warm: float = cell.get("annual_temperature_c", -99.0)
			if bool(cell.get("land", true)) or float(cell.get("ice", 0.0)) < 0.45 or warm < -9.0 or warm > 2.0:
				continue
			var f := RegionView.frame_at(at)
			var dirs := PackedVector3Array([at])
			for out: float in [0.3, 1.5, 6.0, 11.0, 18.0]:
				for i in 12:
					var way := Vector2(sin(TAU * i / 12.0), cos(TAU * i / 12.0))
					dirs.append((at + ((f[2] as Vector3) * way.x + (f[1] as Vector3) * way.y) * (out / km)).normalized())
			var drawn: PackedFloat32Array = main.sim.land_samples(at, 20.0, dirs, main.globe.exaggeration_now)[1]
			var wet := true
			for i in 25:
				wet = wet and drawn[i] < -20.0
			if not wet:
				continue
			var land := Vector2.ZERO
			var peak := 0.0
			for i in 12:
				var top := maxf(drawn[25 + i], maxf(drawn[37 + i], drawn[49 + i]))
				if top > 10.0:
					land += Vector2(sin(TAU * i / 12.0), cos(TAU * i / 12.0)) * top
					peak = maxf(peak, top)
			if peak > best_score:
				best_score = peak
				best = at
				_ice_land = land.normalized() if land != Vector2.ZERO else Vector2.UP
	if best_score < 0.0:
		print("BEAST no frozen sea here to picture a rimbore in")
	print("BEAST ice: %s, high ground %.0f m" % [str(CameraRig.lat_lon_of(best)), best_score])
	return best


# One of them, the one in the thickest ice for a rimbore.
func _living(kind: String) -> Dictionary:
	var best := {}
	var frozen := -1.0
	for b: Dictionary in main.sim.beasts_everywhere():
		if b.kind == kind and int(b.prey) >= 0:
			return b      # one on a hunt is the one to see
	for b: Dictionary in main.sim.beasts_everywhere():
		if b.kind == kind and float(b.size) > 0.8:
			if kind != "rimbore":
				return b
			var ice: float = main.sim.cell_info(main.sim.cell_at(b.at)).get("ice", 0.0)
			if ice > frozen:
				frozen = ice
				best = b
	return best


func _portrait(kind: String, row: Dictionary, opts: Dictionary) -> bool:
	var km := _planet_km()
	var pose: Array = POSES[kind]
	main.rig.frame(row.at, 6.0 / km, 0.4)
	main.sun_hold = _sun_of(row.at, [130.0, 42.0])
	var view: BeastView = main.beast_view
	var a := {}
	for _i in 1200:
		await tree.process_frame
		for e in view._animals.values():
			if e.kind == kind:
				a = e
		if not a.is_empty():
			break
	if a.is_empty():
		print("BEAST %s: it was never drawn" % kind)
		return false
	a.own += (float(pose[1]) - fposmod((main.flow_time + a.own) / pose[0], 1.0)) * pose[0]
	a.struck = -1      # (a rimbore: break the ice where it is now, not where it was before it was posed)
	var sun_up := 17.0 if kind == "rimbore" else 42.0      # low polar sun: a high one burns the snow out
	if a.has("hunting"):      # it is only there after dark
		sun_up = -9.0
	main.sun_hold = _sun_of(a.dir, [130.0, sun_up])
	for i in 2000:
		if i >= 30 and a.show >= 1.0:
			break
		main.flow_time += 1.0 / 30.0
		await tree.process_frame
	if kind == "floewinder" or kind == "rimbore":
		var bay: bool = kind == "floewinder"
		_move_to(a, _bay_spot if bay else _ice_spot, _bay_land if bay else _ice_land, deg_to_rad(float(pose[3])))
		a.struck = -1
		main.sun_hold = _sun_of(a.dir, [130.0, sun_up])
		for i in 90:
			main.flow_time += 1.0 / 30.0
			await tree.process_frame
		if kind == "rimbore":      # the sun low over the camera's shoulder, or its flank is all shadow
			var seen_from: float = atan2(a.heading.x, a.heading.y) + deg_to_rad(float(pose[3]))
			main.sun_hold = _sun_of(a.dir, [rad_to_deg(seen_from) + 72.0, 24.0])
	var length: float = float(row.length_m)
	var land: Dictionary = main.sim.cell_info(main.sim.cell_at(a.dir))
	print("BEAST %s %.0f m, lat lon %s, height %.0f m, %s, %.0f C, %.0f mm, ice %.2f" % [kind, length, str(CameraRig.lat_lon_of(a.dir)), main.sim.ground_height_m(a.dir),
		land.get("biome_name", land.get("biome", "")), land.get("annual_temperature_c", 0.0), land.get("annual_precipitation_mm", 0.0), land.get("ice", 0.0)])
	for shot in [["high", 9.0, 0.7, 44.0], ["far", 0.95, deg_to_rad(float(pose[3])), 26.0], ["near", maxf(float(pose[2]) * length, 115.0) / 1000.0, deg_to_rad(float(pose[3])), float(pose[4])]]:
		if opts.has("only") and shot[0] != opts["only"]:
			continue
		_look(a, shot[1] / km, shot[2], deg_to_rad(shot[3]))
		await _settle(a.dir)
		_look(a, shot[1] / km, shot[2], deg_to_rad(shot[3]))
		if kind == "rimbore" and shot[0] == "near":      # low over the ice, to have the horizon behind it
			_low(a, deg_to_rad(7.0), 1.85, 11.0, -26.0)
			await _settle(a.dir)
		await _picture("%s_%s" % [kind, shot[0]])
		if main.rig.driven():
			main.rig.release(0.0)
		if kind == "gloamstrider" and shot[0] == "near":      # and out in the dark, when it goes about
			main.sun_hold = _sun_of(a.dir, [130.0, -9.0])
			for _i in 30:
				await tree.process_frame
			_look(a, shot[1] / km, shot[2], deg_to_rad(48.0))
			await _settle(a.dir)
			await _picture("%s_night" % kind)
			main.sun_hold = _sun_of(a.dir, [130.0, 42.0])
	if opts.has("film"):
		if kind == "gloamstrider":
			main.sun_hold = _sun_of(a.dir, [130.0, -6.0])
			await _settle(a.dir)
		await _film_of(kind, a, maxf(float(pose[2]) * length, 115.0) / 1000.0 / km, deg_to_rad(float(pose[3])), deg_to_rad(float(pose[4])))
		main.sun_hold = _sun_of(a.dir, [130.0, 42.0])
	if opts.has("flight"):
		await _flight_to(kind, a, maxf(float(pose[2]) * length, 115.0) / 1000.0, deg_to_rad(float(pose[3])), deg_to_rad(float(pose[4])))
	if opts.has("measure"):
		await _cost_of(kind, a, maxf(float(pose[2]) * length, 115.0) / 1000.0 / km, deg_to_rad(float(pose[3])), deg_to_rad(float(pose[4])))
	if opts.has("traces"):
		await _signs_of(kind, a, pose)
	return true


# From orbit down to it, without a stop: what a player who happens on it sees on the way.
func _flight_to(kind: String, a: Dictionary, near_km: float, off: float, tilt: float) -> void:
	var folder := dir.path_join("%s_flight" % kind)
	DirAccess.make_dir_recursive_absolute(folder)
	var frames := int(FLIGHT_S * FILM_FPS)
	var id: Variant = main.beast_view._animals.find_key(a)
	for i in frames + FILM_FPS * 2:
		var here: Dictionary = main.beast_view._animals.get(id, a)
		if not is_same(here, a):      # it is drawn anew on the way down: the same one, at the same moment of its day
			here.own = a.own
			a = here
		var part := smoothstep(0.0, 1.0, minf(float(i) / frames, 1.0))
		var away := ORBIT_KM * pow(near_km / ORBIT_KM, part)
		_look(a, away / _planet_km(), off, lerpf(deg_to_rad(84.0), tilt, smoothstep(300.0, 1.0, away)))
		if i == 0:
			await _settle(a.dir)
		main.flow_time += 1.0 / FILM_FPS
		for _k in 6:      # the land has a tenth of a second to load, as in a flight this long in play
			await tree.process_frame
		await RenderingServer.frame_post_draw
		main.get_viewport().get_texture().get_image().save_jpg(folder.path_join("%03d.jpg" % i), 0.92)


# Frame times close by with the animals drawn, and with none.
func _cost_of(kind: String, a: Dictionary, away: float, off: float, tilt: float) -> void:
	var view: BeastView = main.beast_view
	_look(a, away, off, tilt)
	await _settle(a.dir)
	for shown in [true, false, true, false]:
		view.staged = not shown
		if not shown:
			view.reset()
		var from := Time.get_ticks_msec()
		while Time.get_ticks_msec() - from < 2500 or (shown and view.standing().is_empty() and Time.get_ticks_msec() - from < 8000):
			await tree.process_frame
		var took := PackedFloat64Array()
		var last := Time.get_ticks_usec()
		for _i in 400:
			await tree.process_frame
			var now := Time.get_ticks_usec()
			took.append((now - last) / 1000.0)
			last = now
		took.sort()
		print("BEAST COST %s %s: median %.2f ms, 99th %.2f ms, %d drawn" % [kind, "with" if shown else "without", took[200], took[396], view.standing().size()])
	view.staged = false


# What is left where it was met once it has gone, and its bones, set down here whatever was met.
func _signs_of(kind: String, a: Dictionary, pose: Array) -> void:
	var view: BeastView = main.beast_view
	view.staged = true
	view.reset()
	for what in ["trace", "bones"]:
		var t := {}
		for _i in 600:
			t = view._trace({"kind": kind, "key": "shot-%s-%s" % [kind, what], "at": a.dir, "years": 0.2, "what": what})
			if not t.is_empty():
				break
			await tree.process_frame
		if t.is_empty():
			print("BEAST %s: no %s drawn" % [kind, what])
			continue
		view._traces[what] = t
		t.merge({"at": view._path(t, 100.0) if t.k.has("track") and what == "trace" else Vector2.ZERO, "heading": Vector2.UP, "metre": 1.0 / (_planet_km() * 1000.0)}, true)
		var away := (0.26 if what == "trace" else 0.13) / _planet_km()
		_look(t, away, deg_to_rad(float(pose[3])), deg_to_rad(35.0))
		await _settle(t.dir)
		_look(t, away, deg_to_rad(float(pose[3])), deg_to_rad(35.0))
		await _picture("%s_%s" % [kind, what])
		t.node.queue_free()
		view._traces.erase(what)
	view.staged = false


# At the animal, from an angle off its nose.
func _look(a: Dictionary, away: float, off: float, tilt: float) -> void:
	var ahead: Vector2 = a.heading if a.has("body") else a.get("facing", a.heading)
	var turned := atan2(ahead.x, ahead.y) + PI + off
	# The camera looks at the ground: past it, for one in the air.
	var past: Vector2 = Vector2(sin(turned), cos(turned)) * (float(a.get("over", 0.0)) / tan(tilt))
	main.rig.frame(((a.dir as Vector3) + ((a.east as Vector3) * (a.at.x + past.x) + (a.north as Vector3) * (a.at.y + past.y)) * float(a.metre)).normalized(), away, turned, tilt)


# The same view as `_look` gave, from lower than the player's camera will go this close: the film's
# camera, which keeps no clearance over the ground. It stands `back` times as far off with a longer lens
# (`wide`, degrees): nothing within 70 m of it is drawn. `lift` (metres) raises the point looked at.
func _low(a: Dictionary, tilt: float, back: float, lift: float, wide: float) -> void:
	main.rig.drive(main.rig._t, main.rig._pivot_r + lift * float(a.metre), main.rig.dist * back, main.rig.heading, tilt, 0.0, wide)


func _film_of(kind: String, a: Dictionary, away: float, off: float, tilt: float) -> void:
	var folder := dir.path_join(kind)
	DirAccess.make_dir_recursive_absolute(folder)
	var start := atan2(a.heading.x, a.heading.y) + PI + off
	_look(a, away, off, tilt)
	await _settle(a.dir)
	var seconds := 10.0 if kind == "gloamstrider" else FILM_S      # let the whole echo die away
	for i in int(seconds * FILM_FPS):
		main.flow_time += 1.0 / FILM_FPS
		_look(a, away, start + 0.05 * i / FILM_FPS - atan2(a.heading.x, a.heading.y) - PI, tilt)
		await tree.process_frame
		if kind == "gloamstrider":      # a call starting on the first frame, without a sound device
			await RenderingServer.frame_pre_draw
			a.mat.set_shader_parameter("act", float(i) / FILM_FPS)
		await RenderingServer.frame_post_draw
		if kind == "gloamstrider":
			assert(is_equal_approx(a.mat.get_shader_parameter("act"), float(i) / FILM_FPS))
		main.get_viewport().get_texture().get_image().save_jpg(folder.path_join("%03d.jpg" % i), 0.92)


# The woods as well: they are planted by tasks begun every third of a second, and drawn a few tiles a frame.
func _settle(at: Vector3) -> void:
	await super(at)
	var s: SceneryView = main.society_view.scenery
	var from := Time.get_ticks_msec()
	var quiet := from
	while Time.get_ticks_msec() - from < 20000 and Time.get_ticks_msec() - quiet < 900:
		await tree.process_frame
		if not s._pending.is_empty() or not s.groves._pending.is_empty():
			quiet = Time.get_ticks_msec()
