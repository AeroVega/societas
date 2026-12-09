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
var _floor_texture: ImageTexture
var _previous_overlay := 0
var _busy := false


func setup(main_node: Node) -> void:
	main = main_node
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visible = false
	_panel = PanelContainer.new()
	_panel.set_anchors_and_offsets_preset(Control.PRESET_RIGHT_WIDE)
	_panel.offset_left = -430
	_panel.offset_right = -16
	_panel.offset_top = 16
	_panel.offset_bottom = -16
	_panel.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(_panel)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_panel.add_child(scroll)
	_box = VBoxContainer.new()
	_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_box.custom_minimum_size = Vector2(390, 0)
	_box.add_theme_constant_override("separation", 7)
	scroll.add_child(_box)


# Opens at the eons' suggestion, or at the start already chosen (a world saved
# at the picker reopens there).
func open(chosen := Vector3.ZERO) -> void:
	if is_open or _busy:
		return
	_busy = true
	is_open = true
	visible = true
	main.set_brush(-1)
	main.set_act(0)
	main.set_paused(true)
	_previous_overlay = main.globe.overlay
	_clear()
	_box.add_child(UiTheme.heading("Where the story begins", UiTheme.FONT_SIZE + 6))
	_box.add_child(UiTheme.note("Reading the land the people would meet..."))
	# Let the note draw: the first reading builds the planet's land at full resolution.
	await get_tree().process_frame
	await get_tree().process_frame
	var bytes: PackedByteArray = main.sim.start_floor_map(MAP_WIDTH, MAP_HEIGHT)
	if not bytes.is_empty():
		var image := Image.create_from_data(MAP_WIDTH, MAP_HEIGHT, false, Image.FORMAT_RG8, bytes)
		_floor_texture = ImageTexture.create_from_image(image)
	main.globe.set_overlay(Globe.HARDSHIPS)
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
	for c in _box.get_children():
		c.queue_free()


func _fill() -> void:
	_clear()
	_box.add_child(UiTheme.heading("Where the story begins", UiTheme.FONT_SIZE + 6))
	_box.add_child(UiTheme.note("Click any land on the globe. Green land can begin the story; grey land cannot. The start locks with the rest when you begin."))
	var r := reading
	var title := Label.new()
	title.text = "%s: %s" % [String(r["kind"]).capitalize(), r["region"]]
	title.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	title.add_theme_color_override("font_color", UiTheme.VALUE)
	_box.add_child(title)
	if r["land"]:
		_box.add_child(_floor_row("Fresh water", r["water_ok"], r["water_text"]))
		_box.add_child(_floor_row("Wild food", r["food_ok"], r["food_text"]))
		if not r["passes"]:
			var why := Label.new()
			why.text = r["failure"]
			why.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			why.add_theme_color_override("font_color", UiTheme.WARN)
			_box.add_child(why)
	else:
		var sea := Label.new()
		sea.text = r["failure"]
		sea.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		sea.add_theme_color_override("font_color", UiTheme.WARN)
		_box.add_child(sea)
		return
	if not r["passes"]:
		_box.add_child(UiTheme.note(r["nearest_text"]))
		if r["has_nearest"]:
			_box.add_child(UiTheme.button("Go to the nearest place that passes", func(): pick(r["nearest_direction"])))
	var hard: Dictionary = r.get("hardships", {})
	if not hard.is_empty():
		_box.add_child(UiTheme.heading("How hard it is", UiTheme.FONT_SIZE))
		_box.add_child(UiTheme.note("Difficulty %d%% across the land they will know (1,500 km around). Mana from milestones x%.1f; %.0f mana to begin with." % [
			roundi(float(r["difficulty"]) * 100.0), float(r["mana_scale"]), float(r["opening_mana"])]))
		var rows: Array = hard["readings"].duplicate()
		rows.sort_custom(func(a, b): return a["score"] > b["score"])
		for row in rows.slice(0, 4):
			var line := Label.new()
			line.text = "%s %d%%: %s" % [row["short_name"], roundi(float(row["score"]) * 100.0), row["cause"]]
			line.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			_box.add_child(line)
	if r["passes"]:
		_box.add_child(UiTheme.heading("What they start with", UiTheme.FONT_SIZE))
		for b in r["begins"]:
			var line := Label.new()
			line.text = "%s: %s" % [b["label"], b["text"]]
			line.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			_box.add_child(line)
	_box.add_child(UiTheme.note("Only what the people reach earns mana: a hard start pays more for the same milestones and earns nothing by itself. Once you begin, you never choose a start again."))
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_theme_constant_override("separation", 10)
	row.add_child(UiTheme.button("Back", back))
	var begin := UiTheme.button("Begin the age of life here", _confirm)
	begin.disabled = not r["passes"]
	row.add_child(begin)
	for b in row.get_children():
		(b as Button).custom_minimum_size = Vector2(0, 38)
	_box.add_child(row)


func _floor_row(label: String, ok: bool, text: String) -> Control:
	var l := Label.new()
	l.text = "%s %s" % ["Passes" if ok else "Fails", label.to_lower() + ". " + text]
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_color_override("font_color", UiTheme.TEXT if ok else UiTheme.WARN)
	return l


func _confirm() -> void:
	if not is_open or not reading.get("passes", false):
		return
	var at: Vector3 = reading["direction"]
	close()
	main.sim.choose_start(at)
	main.begin_age_of_life()
