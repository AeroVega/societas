# Sprint 10 captures (--land-shots=<dir> --save=<path> [--stage=<name>]):
# a bigger hand. Opens a Part 2 save paused and takes the same views every
# time, so a before and an after compare at the same viewport and state.
#   --stage=land     the land itself, interface hidden: the homeland's river
#                    valleys, the high country to the north-west and the
#                    dry plain to the north-east, each regional and close up
#   --stage=relief   the readability layer's parts off and on (relief
#                    shading, contour lines, cover patterns), same views
#   --stage=tools    the two tools on the default world: a notch cut into the
#                    hills 110 km north-west (district 174285), ground raised
#                    on the floodplain 90 km east (175222), salt refused in a
#                    river valley and laid bare in a dry basin 830 km west
#                    (171120); each before and after from the same camera,
#                    the previews, then 40 years on: what the pointer says
#   --stage=shore:<sunk cell>:<raised cell>
#                    Sandbox crosses the shore: the save is played as
#                    Sandbox, a lived coast is lowered under the sea (a
#                    stroke over three rings) and a sea floor raised into
#                    land (one stroke over six); each before and after from
#                    the same camera, then five years on
extends RefCounted

const NOTCH_CELL := 174285
const REFUGE_CELL := 175222
const SALT_CELL := 171120

var main: Node
var tree: SceneTree
var dir := ""


func _shot(name: String, frames := 14) -> void:
	for i in frames:
		await tree.process_frame
	await RenderingServer.frame_post_draw
	var path := dir.path_join(name + ".png")
	main.get_viewport().get_texture().get_image().save_png(path)
	print("saved ", path)


func _wait_for(cond: Callable, seconds := 60.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			return true
	return false


func _year() -> int:
	return int(floor(main.state["era_years"])) + 1


# A direction `km` from `from` toward a compass bearing (degrees from north).
func offset(from: Vector3, bearing_deg: float, km: float) -> Vector3:
	var f: Array = RegionView.frame_at(from)
	var toward: Vector3 = ((f[1] as Vector3) * cos(deg_to_rad(bearing_deg)) + (f[2] as Vector3) * sin(deg_to_rad(bearing_deg))).normalized()
	var radius_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var a := km / radius_km
	return (from.normalized() * cos(a) + toward * sin(a)).normalized()


func look(target: Vector3, dist: float, heading_deg := 0.0, tilt_deg := 50.0) -> void:
	main.come_down(true)
	main.rig.frame(target.normalized(), dist, deg_to_rad(heading_deg), deg_to_rad(tilt_deg))
	await tree.create_timer(1.8).timeout


func quiet() -> void:
	# Paused, no snapshot comes: the close-up layers (villages, rivers) are
	# drawn again for this view now, as a new snapshot would.
	main.society_view.sync(main.state)
	main.ui.part2.tip_frozen = true
	main.ui.part2._set_tip({})
	var sv = main.society_view
	for v in sv._voice_labels:
		(v["label"] as Node).queue_free()
	sv._voice_labels.clear()
	var voices: Array = main.sim.get_voices()
	if not voices.is_empty():
		sv._voice_seen = int(voices[-1]["id"])


func load_save(save_path: String) -> bool:
	if not FileAccess.file_exists(save_path):
		print("land shots: no save at ", save_path)
		return false
	main.sim.load_bytes(FileAccess.get_file_as_bytes(save_path))
	main.set_paused(true)
	main._forget_planet()
	if not await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("locked", false), 60.0):
		push_error("land shots: could not load %s (%s)" % [save_path, main.state.get("message", "")])
		return false
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	print("land shots: loaded year %d" % _year())
	return true


# The views every stage compares: name, target, distance, heading, tilt.
func views() -> Array:
	var home: Vector3 = main.region_view.center
	var dry := offset(home, 35.0, 380.0)
	for p in main.state["society"]["peoples"]:
		if int(p["id"]) == 1 and p.has("direction"):
			dry = p["direction"]
	return [
		["home_regional", home, 0.12, 0.0, 55.0],
		["home_close", home, 0.035, 0.0, 52.0],
		["high_regional", offset(home, 315.0, 220.0), 0.12, 315.0, 40.0],
		["high_close", offset(home, 315.0, 300.0), 0.035, 315.0, 35.0],
		["dry_regional", dry, 0.12, 35.0, 55.0],
		["dry_close", dry, 0.035, 35.0, 52.0],
	]


func run(main_node: Node, out_dir: String, save_path: String, stage: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	if stage == "land" or stage == "":
		await _land()
	if stage == "tools":
		await _tools()
	if stage == "relief":
		await _relief()
	if stage.begins_with("shore:"):
		var parts := stage.split(":")
		await _shore(int(parts[1]), int(parts[2]))
	print("land shots done, year %d" % _year())


func _land() -> void:
	var ways := {}
	for g in main.groups():
		var k := "people %d way %d" % [int(g.get("people", -1)), int(g.get("way", -1))]
		ways[k] = int(ways.get(k, 0)) + 1
	print("land shots: villages by people and way: ", ways)
	for v in views():
		await look(v[1], v[2], v[3], v[4])
		quiet()
		main.ui.visible = false
		await _shot("land_" + String(v[0]))
		main.ui.visible = true
	main.toggle_region_view()
	await tree.create_timer(2.0).timeout
	main.ui.visible = false
	await _shot("land_planet")
	main.ui.visible = true


func _dir(cell: int) -> Vector3:
	return main.sim.cell_info(cell).get("direction", Vector3.ZERO)


func _tip_at(dir: Vector3) -> void:
	var cam: Camera3D = main.get_viewport().get_camera_3d()
	var p: Vector2 = main.society_view._screen_point(cam, dir.normalized() * 1.0005)
	main.ui.part2.show_tip_at(p)


func _mana() -> float:
	return float(main.state.get("society", {}).get("mana", 0.0))


func _wait_snapshot(seconds := 1.5) -> void:
	await tree.create_timer(seconds).timeout


# One stroke as the player makes it: aim, wait for the preview, click.
func _stroke(dir: Vector3, raise: bool, step: float) -> Dictionary:
	main.set_tool(main.SHAPE_TOOL)
	main.set_shape(raise, step)
	main.set_tool_target(dir)
	await _wait_for(func(): return main.state.get("shape_preview", {}).get("valid", false) and \
		(main.state.get("shape_preview", {}).get("direction", Vector3.ZERO) as Vector3).angle_to(dir) < 1e-4, 6.0)
	var sp: Dictionary = main.state.get("shape_preview", {})
	var serial: int = int(main.state["society"].get("land_serial", 0))
	print("  stroke %s %d m at %s: valid %s, cost %.1f, mana %.1f, %s %s" % ["raise" if raise else "lower", int(step),
		str(dir), str(sp.get("valid", false)), float(sp.get("cost", 0.0)), _mana(), String(sp.get("summary", "")), String(sp.get("reason", ""))])
	if sp.get("valid", false) and sp.get("affordable", false):
		main.sim.shape_land(dir, raise, step)
		await _wait_for(func(): return int(main.state["society"].get("land_serial", 0)) > serial, 6.0)
	return sp


func _views_of(dir: Vector3, heading: float, tag: String) -> void:
	print("  %s: patch %s" % [tag, main.region_view._built_for])
	await look(dir, 0.022, heading, 72.0)
	quiet()
	main.ui.visible = false
	await _shot(tag + "_top", 30)
	main.ui.visible = true
	await look(dir, 0.10, heading, 42.0)
	quiet()
	main.ui.visible = false
	await _shot(tag + "_regional", 30)
	await look(dir, 0.03, heading, 38.0)
	quiet()
	await _shot(tag + "_close", 30)
	main.ui.visible = true


func _tools() -> void:
	var notch := _dir(NOTCH_CELL)
	var refuge := _dir(REFUGE_CELL)
	var salt := _dir(SALT_CELL)
	print("tools: year %d, mana %.1f" % [_year(), _mana()])
	# 1. The notch: before, the preview, three strokes, after.
	await _views_of(notch, 315.0, "notch_before")
	await look(notch, 0.05, 315.0, 45.0)
	quiet()
	main.set_tool(main.SHAPE_TOOL)
	main.set_shape(false, 200.0)
	main.set_tool_target(notch)
	await _wait_for(func(): return main.state.get("shape_preview", {}).get("valid", false), 6.0)
	await tree.create_timer(0.8).timeout
	main.ui.part2.update(main.state, true)
	await _shot("notch_preview", 20)
	for i in 3:
		await _stroke(notch, false, 200.0)
	main.set_tool(-1)
	main.set_tool_target(Vector3.ZERO)
	await _wait_snapshot(2.5)
	await _views_of(notch, 315.0, "notch_after")
	# 2. Higher ground on the floodplain east of the homeland.
	await _views_of(refuge, 250.0, "refuge_before")
	await look(refuge, 0.05, 250.0, 45.0)
	quiet()
	main.set_tool(main.SHAPE_TOOL)
	main.set_shape(true, 200.0)
	main.set_tool_target(refuge)
	await _wait_for(func(): return main.state.get("shape_preview", {}).get("valid", false), 6.0)
	await tree.create_timer(0.8).timeout
	main.ui.part2.update(main.state, true)
	await _shot("refuge_preview", 20)
	for i in 2:
		await _stroke(refuge, true, 200.0)
	main.set_tool(-1)
	main.set_tool_target(Vector3.ZERO)
	await _wait_snapshot(2.5)
	await _views_of(refuge, 250.0, "refuge_after")
	# 3. Salt: refused in a river valley (free), laid bare in a dry basin.
	var home: Vector3 = main.region_view.center
	await look(home, 0.05, 0.0, 45.0)
	quiet()
	main.set_tool(main.REVEAL_TOOL)
	main.set_tool_target(home)
	await _wait_for(func(): return main.state.get("reveal_preview", {}).get("armed", false) and \
		(main.state.get("reveal_preview", {}).get("direction", Vector3.ZERO) as Vector3).angle_to(home) < 0.01, 6.0)
	await tree.create_timer(0.8).timeout
	main.ui.part2.update(main.state, true)
	var refused: Dictionary = main.state.get("reveal_preview", {})
	print("  salt at home: valid %s, %s" % [str(refused.get("valid", false)), String(refused.get("reason", ""))])
	await _shot("salt_refused", 20)
	var mana_before := _mana()
	main.set_tool_target(salt)
	await look(salt, 0.05, 270.0, 45.0)
	quiet()
	await _wait_for(func(): return main.state.get("reveal_preview", {}).get("valid", false), 8.0)
	await tree.create_timer(0.8).timeout
	main.ui.part2.update(main.state, true)
	var vp: Dictionary = main.state.get("reveal_preview", {})
	print("  salt in the basin: valid %s, %s; mana %.1f (unchanged by the refusal: %s)" % [str(vp.get("valid", false)),
		String(vp.get("summary", "")), _mana(), str(absf(_mana() - mana_before) < 1e-6)])
	await _shot("salt_preview", 20)
	var deposits := int(main.state["society"].get("deposits", []).size())
	main.sim.reveal_salt(salt)
	main.set_tool(-1)
	main.set_tool_target(Vector3.ZERO)
	await _wait_for(func(): return main.state["society"].get("deposits", []).size() > deposits, 6.0)
	await _wait_snapshot(2.0)
	await look(salt, 0.05, 270.0, 45.0)
	quiet()
	main.ui.visible = false
	await _shot("salt_after_land", 20)
	main.ui.visible = true
	await tree.process_frame
	var badges: Array = main.society_view._deposit_badges
	if not badges.is_empty():
		var b: Control = badges[0]["badge"]
		main.ui.part2.show_tip_at(b.position + b.size * 0.5)
	await _shot("salt_after_tip", 10)
	main.ui.part2.tip_frozen = false
	# 4. Forty years on, at a year a second: what came of it (time doesn't
	# stop for warnings here, so the forty years run through).
	main.sim.set_attention(0)
	main.set_speed(main.part2_speed(1.0))
	main.set_paused(false)
	var start := _year()
	await _wait_for(func(): return _year() >= start + 40, 120.0)
	main.set_paused(true)
	await _wait_snapshot(2.0)
	print("tools: year %d, mana %.1f" % [_year(), _mana()])
	for e in main.state["society"].get("land_edits", []):
		print("  edit %d: route %d, village %d, water %s" % [int(e["id"]), int(e["route_record"]), int(e["settle_record"]), str(e.get("route_before", false))])
	for d in main.state["society"].get("deposits", []):
		print("  deposit %d: use %d" % [int(d["id"]), int(d["use_record"])])
	await look(notch, 0.05, 315.0, 45.0)
	quiet()
	main.ui.visible = false
	await _shot("notch_later_land", 20)
	main.ui.visible = true
	_tip_at(notch)
	await _shot("notch_later_tip", 10)
	main.ui.part2.tip_frozen = false
	await look(refuge, 0.05, 250.0, 45.0)
	quiet()
	_tip_at(refuge)
	await _shot("refuge_later_tip", 10)
	main.ui.part2.tip_frozen = false
	main.toggle_history()
	await tree.create_timer(1.5).timeout
	await _shot("record", 10)
	main.toggle_history()


# The readability layer's parts, off and on, from the same views (for the report).
func _relief() -> void:
	var notch := _dir(NOTCH_CELL)
	for v in [["high_close", offset(main.region_view.center, 315.0, 300.0), 0.035, 315.0, 35.0], ["notch_top", notch, 0.022, 315.0, 72.0],
			["home_regional", main.region_view.center, 0.12, 0.0, 55.0]]:
		await look(v[1], v[2], v[3], v[4])
		quiet()
		main.ui.visible = false
		for mode in [[0.0, 0.0, 0.0, "off"], [1.0, 0.0, 0.0, "relief"], [1.0, 1.0, 0.0, "relief_contours"], [1.0, 1.0, 1.0, "all"]]:
			main.globe._set_surface("land_relief", mode[0])
			main.globe._set_surface("land_contours", mode[1])
			main.globe._set_surface("land_patterns", mode[2])
			await _shot("relief_%s_%s" % [v[0], mode[3]], 12)
		main.ui.visible = true


# A broad stroke as Sandbox makes it, with its reach in rings.
func _broad(dir: Vector3, raise: bool, rings: int) -> void:
	var serial: int = int(main.state["society"].get("land_serial", 0))
	main.sim.shape_land(dir, raise, 2000.0, rings)
	await _wait_for(func(): return int(main.state["society"].get("land_serial", 0)) > serial, 10.0)


func _shore_views(dir: Vector3, tag: String) -> void:
	await look(dir, 0.10, 0.0, 45.0)
	quiet()
	main.ui.visible = false
	await _shot(tag + "_regional", 30)
	await look(dir, 0.04, 0.0, 50.0)
	quiet()
	await _shot(tag + "_close", 30)
	main.ui.visible = true


func _shore(sink_cell: int, rise_cell: int) -> void:
	# A save from before the name is asked for it: named here, so the dialog
	# doesn't cover the views (and no emergence save is written over the player's).
	await tree.create_timer(1.0).timeout
	if String(main.state.get("species", {}).get("name", "")) == "":
		main.sim.name_species("Kamivi")
	main.sim.choose_mode(1)  # Sandbox
	if main.name_dialog.is_open:
		main.name_dialog._close()
	await _wait_for(func(): return int(main.state["society"].get("mode", 0)) == 1, 6.0)
	print("shore: mode %d" % int(main.state["society"].get("mode", 0)))
	var sink := _dir(sink_cell)
	var rise := _dir(rise_cell)
	await _shore_views(sink, "shore_sink_before")
	for i in 4:
		await _broad(sink, false, 3)
	print("shore: sunk, %d strokes" % int(main.state["society"].get("land_serial", 0)))
	await _shore_views(sink, "shore_sink_after")
	await _shore_views(rise, "shore_rise_before")
	await _broad(rise, true, 6)
	print("shore: raised, %d strokes" % int(main.state["society"].get("land_serial", 0)))
	await _shore_views(rise, "shore_rise_after")
	var end: float = float(main.state["era_years"]) + 5.0
	main.set_paused(false)
	await _wait_for(func(): return float(main.state["era_years"]) >= end, 240.0)
	main.set_paused(true)
	await tree.create_timer(1.5).timeout
	await _shore_views(sink, "shore_sink_later")
	await _shore_views(rise, "shore_rise_later")
	for e in main.sim.get_record():
		if String(e.get("title", "")).begins_with("The water took"):
			print("  record: ", String(e.get("text", "")))
