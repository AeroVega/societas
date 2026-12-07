# Dec 7 captures and measurement (--slow-shots=<dir> --save=<path> [--earth]):
# Part 2 at the slow speeds (a second a second to a week a second) over a
# walkthrough save, to see which of the view's animations run. For each speed
# it runs time for a few seconds, close up and from orbit, and prints what
# moved: the era clock, the sun, the clouds' and currents' clock (flow_time), the
# routes' traffic, and how much of the picture changed between two frames.
# Frames are saved for the matched before and after captures. With --earth the
# Options setting "Count Earth years" is on. Nothing is written to the player's
# settings.
extends "res://scripts/land_shots.gd"

const SPEEDS := [0, 1, 2, 3, 4]
const SPAN_S := 6.0


func _small() -> Image:
	var img: Image = main.get_viewport().get_texture().get_image()
	img.resize(192, 108, Image.INTERPOLATE_BILINEAR)
	img.convert(Image.FORMAT_L8)
	return img


func _diff(a: Image, b: Image) -> float:
	var da := a.get_data()
	var db := b.get_data()
	var total := 0.0
	for i in da.size():
		total += absf(float(da[i]) - float(db[i]))
	return total / float(da.size()) / 255.0 * 100.0


func _sample() -> Dictionary:
	var sv = main.society_view
	return {
		"era": float(main.state.get("era_years", 0.0)),
		"sun_lon": main._sun_lon,
		"sun_decl": main._sun_decl,
		"flow": main.flow_time,
		"traffic": sv._traffic_phase,
		"yps": main.speed_years_per_second(),
		"events": main.state.get("society", {}).get("events", []).size(),
	}


func _probe(view: String, speed: int, tag: String) -> void:
	main.set_speed(speed)
	main.set_paused(false)
	await tree.create_timer(1.0).timeout
	var a_img := _small()
	var a := _sample()
	await _shot("%s_%s_speed%d_a" % [tag, view, speed], 2)
	await tree.create_timer(SPAN_S).timeout
	var b_img := _small()
	var b := _sample()
	await _shot("%s_%s_speed%d_b" % [tag, view, speed], 2)
	main.set_paused(true)
	print("SLOWPROBE %s %s speed %d: era +%s planet yr, sun dlon %s decl %s rad, flow +%s s, traffic +%s, picture changed %.3f %%, paused %s" % [
		tag, view, speed, str(b["era"] - a["era"]), str(snappedf(b["sun_lon"] - a["sun_lon"], 0.0001)),
		str(snappedf(b["sun_decl"] - a["sun_decl"], 0.0001)), str(snappedf(b["flow"] - a["flow"], 0.01)),
		str(snappedf(b["traffic"] - a["traffic"], 0.0001)), _diff(a_img, b_img), str(main.state.get("paused", false))])


func run_slow(main_node: Node, out_dir: String, save_path: String, earth: bool) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	Game.settings["earth_years"] = earth
	Game.settings_changed.emit()
	main.sim.set_attention(0)
	var tag := "earth" if earth else "planet"
	var home: Vector3 = main.region_view.center
	# The time bar at a day a second, in the planet's day or Earth's (the Options switch).
	main.set_speed(3)
	await tree.create_timer(0.6).timeout
	print("SLOWUI %s: time bar says '%s', clock '%s'" % [tag, main.ui._speed_label.text, main.ui._clock.text])
	await _shot("%s_timebar_day_per_second" % tag, 6)
	# Close up on the homeland (the sun holds its late-morning light unless time is slow enough to watch).
	main.ui.visible = false
	look(home, 0.06, 40.0, 30.0)
	await tree.create_timer(1.5).timeout
	for s in SPEEDS:
		await _probe("closeup", s, tag)
	# The weather: a paid rain on the homeland's plain at each slow speed; how much of its cloud shows after 6 s of play.
	for s in SPEEDS:
		var before_n: int = main.state["society"]["events"].size()
		main.sim.rain(main.state["species"]["plain_direction"])
		main.set_speed(s)
		main.set_paused(false)
		await tree.create_timer(SPAN_S).timeout
		var clouds := 0.0
		var ground := 0.0
		var evs: Array = main.state["society"]["events"]
		if evs.size() > before_n:  # the cast's own rain (its echo follows it), not the earlier casts'
			clouds = float(evs[before_n].get("clouds", 0.0))
			ground = float(evs[before_n].get("ground", 0.0))
		main.set_paused(true)
		print("SLOWWEATHER %s speed %d: rain cloud %.2f, wet ground %.2f after %.0f s of play, %d events" % [
			tag, s, clouds, ground, SPAN_S, main.state["society"]["events"].size()])
		await _shot("%s_rain_speed%d" % [tag, s], 2)
	# From orbit.
	main.toggle_region_view()
	main.rig.set_view(atan2(home.x, home.z), asin(home.y) + 0.15, 1.9)
	await tree.create_timer(1.0).timeout
	for s in SPEEDS:
		await _probe("orbit", s, tag)
	print("slow shots done")
