# "Where the story begins" (the start sprint): at the commit the player points
# at any land on the globe and reads, for that place, how hard it is and why,
# and what the first people would start with. Only a place that passes the
# floor (fresh water within a short walk, wild food through a bad year) can be
# confirmed; the map greys out the rest, the card says which part failed and by
# how much, and offers the nearest place that passes. Confirming sends the
# start (SimCore.choose_start) and then the commit, so the start locks with the
# rest of the lock list. Readings come from the core (SimCore.start_reading).
class_name StartPicker
extends Control

const MAP_WIDTH := 224
const MAP_HEIGHT := 112
const FLOOR_LAYER := 9  # the globe shader's start-floor layer (globe_common.gdshaderinc)

var main: Node
var is_open := false
var reading: Dictionary = {}
var _panel: PanelContainer
var _box: VBoxContainer
var _foot: HBoxContainer
var _marker: Control
var _floor_texture: ImageTexture
var _previous_overlay := 0
var _busy := false


func setup(main_node: Node) -> void:
	main = main_node
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visible = false
	_marker = Control.new()
	_marker.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_marker.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_marker.draw.connect(_draw_marker)
	add_child(_marker)
	# Where the workspace stands (GameShell), and as wide.
	_panel = PanelContainer.new()
	add_child(_panel)
	var parts := ShellTheme.dialog(_panel, GameShell.WIDTH - 40.0)
	_panel.theme_type_variation = ""
	_panel.add_theme_stylebox_override("panel", UiTheme._elevated_box(ShellTheme.SURFACE, UiTheme.LINE, 5, 20, 8))
	_panel.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	_panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_panel.offset_right = -GameShell.EDGE
	_panel.offset_top = GameShell.BAR + GameShell.EDGE
	_panel.mouse_filter = Control.MOUSE_FILTER_STOP
	_box = parts[0]
	_foot = parts[1]


# Opens at the eons' suggestion, or at the start already chosen (a world saved
# at the picker reopens there).
func open(chosen := Vector3.ZERO) -> void:
	if is_open or _busy:
		return
	_busy = true
	is_open = true
	visible = true
	main.hand.take("")
	main.set_paused(true)
	_previous_overlay = main.globe.overlay
	_clear()
	_box.add_child(ShellPage.small("Reading the land the people would meet…"))
	# Let the note draw: the first reading builds the planet's land at full resolution.
	await get_tree().process_frame
	await get_tree().process_frame
	var bytes: PackedByteArray = main.sim.start_floor_map(MAP_WIDTH, MAP_HEIGHT)
	if not bytes.is_empty():
		var image := Image.create_from_data(MAP_WIDTH, MAP_HEIGHT, false, Image.FORMAT_RG8, bytes)
		_floor_texture = ImageTexture.create_from_image(image)
	main.globe.set_overlay(Globe.HARDSHIPS)
	main._sync_cartography_mode()
	_busy = false
	var first: Dictionary = main.sim.start_reading(chosen) if chosen != Vector3.ZERO else main.sim.start_suggestion()
	if first.is_empty():
		close()
		return
	_show(first)
	main.show_place(first["direction"], main.rig.target_distance)


func close() -> void:
	if not is_open:
		return
	is_open = false
	visible = false
	main.globe.set_selected(-1)
	main.globe.set_hardship_map(null, Vector3.ZERO, -2)
	main.globe.set_overlay(_previous_overlay)
	main._sync_cartography_mode()


# Back to the lock list.
func back() -> void:
	close()
	main.commit_panel.open()


# A click on the globe while the picker is open.
func pick(direction: Vector3) -> void:
	if not is_open or _busy:
		return
	var r: Dictionary = main.sim.start_reading(direction)
	if not r.is_empty():
		_show(r)


func _show(r: Dictionary) -> void:
	reading = r
	main.globe.set_hardship_map(_floor_texture, r["direction"], FLOOR_LAYER)
	main.globe.set_selected(main.sim.cell_at(r["direction"]))
	_fill()


func _clear() -> void:
	ShellTheme.empty(_box)
	ShellTheme.empty(_foot)
	_box.add_child(ShellTheme.label("Where the story begins", ShellTheme.TITLE, ShellTheme.TEXT, ShellTheme.bold()))


func _process(_delta: float) -> void:
	if is_open and _marker != null:
		_marker.queue_redraw()


func _draw_marker() -> void:
	if not is_open or reading.is_empty() or main == null or main.rig == null:
		return
	var dir: Vector3 = reading.get("direction", Vector3.ZERO)
	if dir == Vector3.ZERO:
		return
	var pt: Vector3 = main.rig.surface_at(dir.normalized())
	if main.rig.behind(pt):
		return
	var pos: Vector2 = main.rig.screen_point(pt)
	var ok := bool(reading.get("passes", false))
	var accent := Color(1.0, 0.90, 0.48) if ok else Color(1.0, 0.48, 0.34)
	var dark := Color(0.04, 0.05, 0.08, 0.94)
	# If invalid and nearest passing site exists, draw a dashed guide line to it.
	if not ok and reading.get("has_nearest", false):
		var ndir: Vector3 = reading.get("nearest_direction", Vector3.ZERO)
		if ndir != Vector3.ZERO:
			var npt: Vector3 = main.rig.surface_at(ndir.normalized())
			if not main.rig.behind(npt):
				var npos: Vector2 = main.rig.screen_point(npt)
				_marker.draw_dashed_line(pos, npos, Color(1.0, 0.90, 0.48, 0.85), 2.0, 7.0)
				_marker.draw_circle(npos, 7.0, dark)
				_marker.draw_circle(npos, 4.5, Color(1.0, 0.90, 0.48))
	# High-contrast target reticle on the selected site.
	_marker.draw_arc(pos, 15.0, 0.0, TAU, 36, dark, 5.0, true)
	_marker.draw_arc(pos, 15.0, 0.0, TAU, 36, Color.WHITE, 2.5, true)
	for v: Vector2 in [Vector2(-22, 0), Vector2(22, 0), Vector2(0, -22), Vector2(0, 22)]:
		var inner: Vector2 = v.normalized() * 10.0
		_marker.draw_line(pos + inner, pos + v, dark, 4.0, true)
		_marker.draw_line(pos + inner, pos + v, accent, 2.0, true)
	_marker.draw_circle(pos, 4.5, dark)
	_marker.draw_circle(pos, 2.8, accent)
	# Readable dark pill badge above the reticle.
	var font := ShellTheme.bold()
	var fs := ShellTheme.px(ShellTheme.MIN_FONT)
	var badge := "Selected · Can begin here" if ok else "Selected · Cannot begin here"
	var tw := font.get_string_size(badge, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x + 20.0
	var th := maxf(28.0, fs + 12.0)
	var rect := Rect2(pos + Vector2(-tw * 0.5, -th - 24.0), Vector2(tw, th))
	_marker.draw_rect(rect, dark)
	_marker.draw_rect(rect, accent, false, 1.5)
	var ty := rect.position.y + th * 0.5 + (font.get_ascent(fs) - font.get_descent(fs)) * 0.5
	_marker.draw_string(font, Vector2(rect.position.x + 10.0, ty), badge, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, accent)


func _fill() -> void:
	_clear()
	_box.add_child(ShellPage.small("Click any land on the globe. Bright gold land can begin the story; dark hatched land is too harsh. If the land changes on the way so that this place no longer can, they begin at the nearest that can."))
	var key := HFlowContainer.new()
	key.add_theme_constant_override("h_separation", 14)
	key.add_theme_constant_override("v_separation", 4)
	for item in [[Color(0.95, 0.80, 0.36), "Can begin here"], [Color(0.14, 0.16, 0.21), "Too harsh (hatched)"], [Color.WHITE, "Selected site"]]:
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		var sw := ColorRect.new()
		sw.color = item[0]
		sw.custom_minimum_size = Vector2(14, 14)
		sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(sw)
		row.add_child(ShellTheme.label(item[1], ShellTheme.MIN_FONT, ShellTheme.TEXT, null, false))
		key.add_child(row)
	_box.add_child(key)
	var r := reading
	_box.add_child(ShellTheme.label("%s, %s" % [ShellPage.sentence(String(r["region"])), String(r["kind"]).to_lower()], ShellTheme.SECTION, ShellTheme.TEXT, ShellTheme.bold()))
	_foot.add_child(ShellTheme.button("Back", back))
	var begin := ShellTheme.button("Begin the age of life here", _confirm, "PrimaryButton")
	begin.disabled = not r["passes"]
	if begin.disabled:
		begin.tooltip_text = "Choose a bright gold site with enough fresh water and wild food, or click “Go to the nearest place that can”."
	_foot.add_child(begin)
	for b in _foot.get_children():
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	if not r["land"]:
		_box.add_child(ShellPage.para(r["failure"], ShellTheme.LOSS))
		return
	if not r["passes"]:
		_box.add_child(ShellPage.para(r["failure"], ShellTheme.LOSS))
		_box.add_child(ShellPage.small(r["nearest_text"]))
		if r["has_nearest"]:
			_box.add_child(ShellTheme.button("Go to the nearest place that can", func(): pick(r["nearest_direction"])))
	_floor(_box, "Fresh water", r["water_ok"], r["water_text"])
	_floor(_box, "Wild food", r["food_ok"], r["food_text"])
	var hard: Dictionary = r.get("hardships", {})
	if not hard.is_empty():
		_section("How hard it is")
		_box.add_child(ShellPage.fact("Across the land they will know", "%d%%" % roundi(float(r["difficulty"]) * 100.0)))
		var rows: Array = hard["readings"].duplicate()
		rows.sort_custom(func(a, b): return a["score"] > b["score"])
		for row in rows.slice(0, 4):
			_box.add_child(ShellPage.small("%s, %d%%: %s" % [row["short_name"], roundi(float(row["score"]) * 100.0), row["cause"]]))
		if main.managing():
			_box.add_child(ShellPage.small("You begin with %.0f Mana. What the people reach pays %.1f times the usual here." % [float(r["opening_mana"]), float(r["mana_scale"])]))
	if r["passes"]:
		_section("What they start with")
		for b in r["begins"]:
			var line := VBoxContainer.new()
			line.add_theme_constant_override("separation", 0)
			line.add_child(ShellPage.para(b["label"]))
			line.add_child(ShellPage.small(b["text"]))
			_box.add_child(line)


func _section(title: String) -> void:
	var gap := Control.new()
	gap.custom_minimum_size.y = 6
	_box.add_child(gap)
	_box.add_child(UiTheme.heading(title))


static func _floor(box: Control, what: String, ok: bool, text: String) -> void:
	var line := VBoxContainer.new()
	line.add_theme_constant_override("separation", 0)
	line.add_child(ShellPage.fact(what, "Enough" if ok else "Too little", ShellTheme.GAIN if ok else ShellTheme.LOSS))
	line.add_child(ShellPage.small(text))
	box.add_child(line)


func _confirm() -> void:
	if not is_open or not reading.get("passes", false):
		return
	var at: Vector3 = reading["direction"]
	close()
	main.sim.choose_start(at)
	main.begin_age_of_life()
