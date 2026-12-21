# Sandbox and Chronicles: the resource editor (sim/play.h). One place on the
# map, everything the simulation treats as a resource there, and for each an
# edit up or down. Natural sources (forest, ore, salt, soil, game, fish, the
# wild kinds) change the land; people still have to find, reach, work and want
# them. What a village owns (its stores, the crops it sows and the herds it
# keeps) is edited only in Sandbox. Every edit is planned by the core first:
# what it costs, who it touches, before and after.
extends VBoxContainer

# ResourceKind (sim/modes.h).
const KIND_WILD := 4
const KIND_STOCK := 5
const KIND_KEPT := 8

var main: Node
var _where := Vector3.ZERO
var _rings := 0
var _site := {}
var _plan := {}
var _place: Label
var _rings_row: HBoxContainer
var _rings_pick: OptionButton
var _rows: VBoxContainer
var _plan_box: VBoxContainer
var _plan_title: Label
var _plan_text: Label
var _affected: VBoxContainer
var _commit: Button
var _key := []
var _waiting := -1   # the edits counted when one was sent: the page reads the place again once it lands


func setup(main_node: Node) -> void:
	main = main_node
	add_theme_constant_override("separation", 6)
	_place = Label.new()
	_place.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_place.custom_minimum_size.x = 300
	add_child(_place)
	add_child(UiTheme.note("Click any known land to read what is there. A forest is not a timber stockpile and a deposit is not a shipment: what people do with a source is theirs."))
	_rings_row = HBoxContainer.new()
	_rings_row.add_theme_constant_override("separation", 6)
	var rl := Label.new()
	rl.text = "Reach"
	_rings_row.add_child(rl)
	_rings_pick = OptionButton.new()
	for i in 4:
		_rings_pick.add_item(["One district", "And the ring around it", "Two rings out", "Three rings out"][i], i)
	_rings_pick.item_selected.connect(func(i: int):
		_rings = i
		_read())
	_rings_row.add_child(_rings_pick)
	add_child(_rings_row)
	_plan_box = VBoxContainer.new()
	_plan_box.add_theme_constant_override("separation", 4)
	var panel := PanelContainer.new()
	panel.add_child(_plan_box)
	add_child(panel)
	_plan_title = UiTheme.heading("")
	_plan_box.add_child(_plan_title)
	_plan_text = UiTheme.note("")
	_plan_box.add_child(_plan_text)
	_affected = VBoxContainer.new()
	_plan_box.add_child(_affected)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_theme_constant_override("separation", 6)
	row.add_child(UiTheme.button("Cancel", func(): _show_plan({})))
	_commit = UiTheme.button("Do it", _do)
	row.add_child(_commit)
	_plan_box.add_child(row)
	_rows = VBoxContainer.new()
	_rows.add_theme_constant_override("separation", 2)
	add_child(_rows)
	_show_plan({})


func begin(where: Vector3) -> void:
	_where = where
	_read()


# A click on the map while the page is open picks the place.
func pick(direction: Vector3) -> bool:
	if not is_visible_in_tree():
		return false
	_where = direction
	_read()
	return true


func refresh(so: Dictionary) -> void:
	_rings_row.visible = bool(so.get("rules", {}).get("broad_land", false))
	if not _rings_row.visible and _rings != 0:
		_rings = 0
		_rings_pick.select(0)
	var edits := int(so.get("resource_edits", 0))
	var key := [so.get("season", 0), edits, so.get("mana", 0.0)]
	if key != _key:
		_key = key
		if _waiting >= 0 and edits != _waiting:
			_waiting = -1
		_read()


func _read() -> void:
	if _where == Vector3.ZERO:
		_place.text = "Click a place on the map."
		_clear_rows()
		_show_plan({})
		return
	_site = main.sim.resource_site(_where, _rings)
	_clear_rows()
	if not _site.get("valid", false):
		_place.text = String(_site.get("reason", "Click known land."))
		_show_plan({})
		return
	var here := String(_site.get("place", ""))
	var village := String(_site.get("group_name", ""))
	_place.text = EonFilm._sentence(here) + ("  ·  " + village if village != "" else "")
	var free: bool = main.free_play()
	var section := ""
	for r in _site.get("rows", []):
		var kind := int(r["kind"])
		var add: Dictionary = r["add"]
		var remove: Dictionary = r["remove"]
		# The wild and kept kinds that can't live here and aren't here are left out: there is nothing to do.
		if kind in [KIND_WILD, KIND_KEPT] and not r["present"] and not add.get("valid", false):
			continue
		# What people own changes only in Sandbox; Chronicles says so once, below.
		if kind in [KIND_STOCK, KIND_KEPT] and not free:
			continue
		var s := _section(kind)
		if s != section:
			section = s
			_rows.add_child(UiTheme.heading(s, UiTheme.FONT_SIZE))
		_rows.add_child(_row(r))
	if not free and _site.get("group", -1) >= 0:
		_rows.add_child(UiTheme.heading("What the village owns", UiTheme.FONT_SIZE))
		_rows.add_child(UiTheme.note("In Chronicles, what they hold, sow and keep changes only by their own work and trade. Change the land, or help them with Acumen."))
	# A plan shown stays current: read again for the same edit.
	if not _plan.is_empty():
		_show_plan(main.sim.plan_resource(int(_plan["kind"]), int(_plan["good"]), bool(_plan["add"]), _where, _rings,
			absf(float(_plan.get("amount", 0.0))) if int(_plan["kind"]) == KIND_STOCK else 0.0, int(_plan.get("group", -1))))


func _section(kind: int) -> String:
	match kind:
		KIND_WILD:
			return "Wild plants and herds"
		KIND_KEPT:
			return "What the village sows and keeps"
		KIND_STOCK:
			return "What the village holds"
		_:
			return "The land"


func _row(r: Dictionary) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 4)
	var name := Label.new()
	name.text = String(r["label"])
	name.custom_minimum_size.x = 112
	name.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 1)
	if r["present"]:
		name.add_theme_color_override("font_color", UiTheme.ACCENT)
	row.add_child(name)
	var state := UiTheme.note(String(r["state"]))
	state.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	state.custom_minimum_size.x = 120
	row.add_child(state)
	for which in ["add", "remove"]:
		var plan: Dictionary = r[which]
		var b := UiTheme.button("+" if which == "add" else "−", func(): _show_plan(plan))
		b.custom_minimum_size = Vector2(30, 0)
		b.disabled = not plan.get("valid", false)
		b.tooltip_text = String(plan.get("name", "")) if plan.get("valid", false) else String(plan.get("reason", ""))
		row.add_child(b)
	return row


func _clear_rows() -> void:
	for c in _rows.get_children():
		c.queue_free()


func _show_plan(plan: Dictionary) -> void:
	_plan = plan
	var box: Control = _plan_box.get_parent()
	box.visible = not plan.is_empty()
	main.society_view.set_focus({}) if main.society_view else null
	if plan.is_empty():
		return
	for c in _affected.get_children():
		c.queue_free()
	if not plan.get("valid", false):
		_plan_title.text = "Not here"
		_plan_text.text = String(plan.get("reason", ""))
		_commit.disabled = true
		_commit.text = "Do it"
		return
	_plan_title.text = String(plan.get("name", ""))
	var cost := float(plan.get("cost", 0.0))
	var text := "%s  →  %s\n%s" % [String(plan.get("before", "")), String(plan.get("after", "")), String(plan.get("summary", ""))]
	var cells: PackedVector3Array = plan.get("cells", PackedVector3Array())
	if cells.size() > 1:
		text += "\n%d districts." % cells.size()
	_plan_text.text = text
	for a in plan.get("affected", []):
		var l := UiTheme.note("%s%s (%s people): %s" % ["perhaps " if a.get("maybe", false) else "", String(a["place"]),
			Part2Hud.num(float(a["people"])), String(a["how"])])
		l.add_theme_color_override("font_color", UiTheme.WARN if a.get("loses", false) else (UiTheme.MUTED if a.get("maybe", false) else Color(0.62, 0.90, 0.70)))
		_affected.add_child(l)
	var price := "free" if main.free_play() else ("%s Mana" % Part2Hud.num(cost))
	_commit.text = "Do it  ·  " + price
	_commit.disabled = not plan.get("affordable", false)
	_commit.tooltip_text = "" if plan.get("affordable", false) else "Not enough Mana: %s needed" % Part2Hud.num(cost)


func _do() -> void:
	if _plan.is_empty() or not _plan.get("valid", false) or not _plan.get("affordable", false):
		return
	var kind := int(_plan["kind"])
	var amount := absf(float(_plan.get("amount", 0.0))) if kind == KIND_STOCK else 0.0
	_waiting = int(main.state.get("society", {}).get("resource_edits", 0))
	main.sim.edit_resource(kind, int(_plan["good"]), bool(_plan["add"]), _where, _rings, amount, int(_plan.get("group", -1)))
	main.ui.flash(String(_plan.get("name", "")) + ". Watch what they make of it.")
	_show_plan({})
