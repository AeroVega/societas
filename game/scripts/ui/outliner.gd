# A Ledger for a Growing World: the outliner. A short list, on the right, of the
# places and peoples the player follows (the ledger's star, or a people's card),
# each with its state at a glance: how many, which way it is going, and any
# trouble. A click goes there; the cross stops following. The list itself is
# the society's (saved, sim/ledger.h), so News That Scales can read it too.
class_name Outliner
extends PanelContainer

const WIDTH := 300

var main: Node
var _box: VBoxContainer
var _rows: VBoxContainer
var _key := ""
var _people_index := {}   # people id -> row in main.ledger_book.peoples
var _place_index := {}    # group id -> row in main.ledger_book.places
var _collapsed := false
var _toggle: Button


func setup(main_node: Node) -> void:
	main = main_node
	place_right()
	_box = VBoxContainer.new()
	_box.add_theme_constant_override("separation", 4)
	add_child(_box)
	var head := HBoxContainer.new()
	_box.add_child(head)
	head.add_child(UiIcons.view("followed", 16, UiTheme.ACCENT))
	var title := Label.new()
	title.text = "Following"
	title.add_theme_color_override("font_color", UiTheme.ACCENT)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	_toggle = UiTheme.button("Hide", func():
		_collapsed = not _collapsed
		_toggle.text = "Show" if _collapsed else "Hide"
		_rows.visible = not _collapsed)
	_toggle.focus_mode = Control.FOCUS_NONE
	head.add_child(_toggle)
	_rows = VBoxContainer.new()
	_rows.add_theme_constant_override("separation", 2)
	_box.add_child(_rows)
	main.ledger_changed.connect(_on_rows)
	visible = false


# Its place in every mode the whole-game shell does not lay out.
func place_right() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	offset_right = -12
	offset_left = -12 - WIDTH
	offset_top = 184
	grow_horizontal = Control.GROW_DIRECTION_BEGIN


# Whether the ledger's rows are wanted for it (something is followed).
func wants_rows() -> bool:
	return main.locked() and not main.followed().is_empty()


func _process(_delta: float) -> void:
	if main == null or main.sim == null:
		return
	var follows: Array = main.followed() if main.locked() else []
	var blocked: bool = main.interface_hidden or UiMotion.is_shown(main.history_panel) or UiMotion.is_shown(main.chronicles_panel) \
		or UiMotion.is_shown(main.ledger_panel) or (main.ui and main.ui.part2.readings_open())
	var show := not follows.is_empty() and not blocked
	if show != visible:
		visible = show
	if show and main.ledger_book.is_empty():
		main.refresh_ledger_now()
	var key := str(follows)
	if key != _key:
		_key = key
		_build(follows)
		_on_rows()


# The rows' controls, made when the list changes and refilled as the rows update (a new
# control's first draw is dear, so they are not remade every refresh).
var _cells := []   # per row: {kind, id, swatch, name, nums, go}


func _build(follows: Array) -> void:
	for c in _rows.get_children():
		c.queue_free()
	_cells.clear()
	for pair in follows:
		var kind := int(pair[0])
		var id := int(pair[1])
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		var sw := ColorRect.new()
		sw.custom_minimum_size = Vector2(10, 10)
		sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(sw)
		var name_button := Button.new()
		name_button.flat = true
		name_button.focus_mode = Control.FOCUS_NONE
		name_button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		name_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		name_button.clip_text = true
		name_button.custom_minimum_size.x = 120
		row.add_child(name_button)
		var nums := Label.new()
		nums.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 2)
		row.add_child(nums)
		row.add_child(UiIcons.button("close", "Stop following", func(): main.follow(kind, id, false), "", 12.0))
		var cell := {"kind": kind, "id": id, "swatch": sw, "name": name_button, "nums": nums, "dir": Vector3.ZERO}
		name_button.pressed.connect(func():
			var d: Vector3 = cell.dir
			if d != Vector3.ZERO:
				main.rig.fly_to(d.normalized(), 0.12 if kind == 0 else 0.012))
		_cells.append(cell)
		_rows.add_child(row)


func _on_rows() -> void:
	var book: Dictionary = main.ledger_book
	_people_index.clear()
	_place_index.clear()
	var peoples: Dictionary = book.get("peoples", {})
	for r in int(peoples.get("count", 0)):
		_people_index[int(peoples.id[r])] = r
	var places: Dictionary = book.get("places", {})
	for r in int(places.get("count", 0)):
		_place_index[int(places.id[r])] = r
	for cell in _cells:
		_fill(cell, book)


func _fill(cell: Dictionary, book: Dictionary) -> void:
	var kind: int = cell.kind
	var id: int = cell.id
	var t: Dictionary = book.get("peoples" if kind == 0 else "places", {})
	var index: Dictionary = _people_index if kind == 0 else _place_index
	var sw: ColorRect = cell.swatch
	var name_button: Button = cell.name
	var nums: Label = cell.nums
	if not index.has(id):
		# Gone: a place abandoned or taken in, a people no more (or rows not built yet).
		sw.color = UiTheme.MUTED
		name_button.text = "(no longer there)" if not t.is_empty() else "…"
		nums.text = ""
		cell.dir = Vector3.ZERO
		return
	var r: int = index[id]
	var people_id := id if kind == 0 else int(t.people[r])
	sw.color = Palette.PEOPLE[posmod(people_id, Palette.PEOPLE.size())]
	var label := Part2Hud.chip_name({"name": t.name[r]}) if kind == 0 else String(t.name[r])
	var now_y := float(main.state.get("era_years", 0.0))
	if main.news_feed and main.news_feed.has_recent_news(kind, id, now_y):
		label = "★ " + label
	name_button.text = label
	cell.dir = t.direction[r]
	var growth := ""
	if float(t.growth_years[r]) > 0.0:
		var g := float(t.growth[r])
		growth = "  ▲%d%%" % roundi(g * 100.0) if g > 0.005 else ("  ▼%d%%" % roundi(-g * 100.0) if g < -0.005 else "  ·")
	var text := Part2Hud.short_number(float(t.population[r])) + growth
	var trouble := ""
	var colour := UiTheme.VALUE
	if kind == 1:
		var tr := int(t.trouble[r])
		if float(t.hunger[r]) > 0.05:
			trouble = "hungry"
			colour = Part2Hud.HUNGER
		elif tr > 0:
			trouble = LedgerPanel.TROUBLE[tr]
			colour = LedgerPanel.TROUBLE_COLOURS[tr]
		name_button.tooltip_text = "%s, %s. %s ahead%s. Click to go there." % [String(t.name[r]), LedgerPanel.rank_word(t, r).to_lower(),
			Part2Hud.months(float(t.food_year[r])), (", " + trouble) if trouble != "" else ""]
	else:
		if int(t.at_war[r]) > 0:
			trouble = "at war"
			colour = Color(1.0, 0.42, 0.32)
		elif float(t.hungry[r]) > 0.05:
			trouble = "%d%% hungry" % roundi(float(t.hungry[r]) * 100.0)
			colour = Part2Hud.HUNGER
		name_button.tooltip_text = "%s: %s people in %d places. Click to go to their largest, %s." % [String(t.name[r]).capitalize(),
			Part2Hud.num(t.population[r]), int(t.cities[r]) + int(t.towns[r]) + int(t.villages[r]) + int(t.camps[r]), String(t.largest_name[r])]
	if trouble != "":
		text += "  " + trouble
	nums.text = text
	nums.add_theme_color_override("font_color", colour)
