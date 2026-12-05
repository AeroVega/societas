# Part 2's side panel (sprint 5): the species, why it arose where it did and
# what it inherits, the dry plain and its harvests, mana, and the one power
# of this age: rain over one region, paid for with mana. Every number comes
# from the core's state; this only lays it out.
class_name Part2Panel
extends VBoxContainer

var main: Node
var _name: Label
var _home: Label
var _why: VBoxContainer
var _why_key := ""
var _plain: Label
var _harvest: Label
var _mana: Label
var _mana_note: Label
var _rain_button: Button
var _rain_note: Label
var _view_button: Button


func setup(main_node: Node) -> void:
	main = main_node
	add_theme_constant_override("separation", 6)
	_name = Label.new()
	_name.add_theme_font_size_override("font_size", 22)
	_name.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	add_child(_name)
	_home = UiTheme.note("")
	add_child(_home)
	var row := HBoxContainer.new()
	var rename := UiTheme.button("Name them…", func(): main.open_naming())
	rename.focus_mode = Control.FOCUS_NONE
	row.add_child(rename)
	_view_button = UiTheme.button("Homeland view (G)", func(): main.toggle_region_view())
	_view_button.focus_mode = Control.FOCUS_NONE
	row.add_child(_view_button)
	add_child(row)

	add_child(UiTheme.heading("Mana"))
	_mana = Label.new()
	_mana.add_theme_font_size_override("font_size", 24)
	_mana.add_theme_color_override("font_color", UiTheme.VALUE)
	add_child(_mana)
	_mana_note = UiTheme.note("")
	add_child(_mana_note)
	var rules: Dictionary = SimCore.society_rules()
	_rain_button = UiTheme.button("Rain (R): %d mana" % int(rules["rain_cost"]), func(): main.set_rain_armed(not main.rain_armed), true)
	_rain_button.focus_mode = Control.FOCUS_NONE
	_rain_button.custom_minimum_size = Vector2(0, 34)
	add_child(_rain_button)
	_rain_note = UiTheme.note("A year of rain over one region: up to %d mm more at the centre, less toward the edge, nothing past %d km. Pick it, then click the land." % [
		int(rules["rain_peak_mm"]), int(rules["rain_radius_km"])])
	add_child(_rain_note)

	add_child(UiTheme.heading("The plain and its harvest"))
	_plain = UiTheme.note("")
	_plain.add_theme_color_override("font_color", UiTheme.TEXT)
	add_child(_plain)
	_harvest = UiTheme.note("")
	add_child(_harvest)

	add_child(UiTheme.heading("Why here"))
	_why = VBoxContainer.new()
	_why.add_theme_constant_override("separation", 4)
	add_child(_why)

	var hist := HBoxContainer.new()
	var h := UiTheme.button("History (Y)", func(): main.toggle_history())
	h.focus_mode = Control.FOCUS_NONE
	hist.add_child(h)
	var r := UiTheme.button("Replay the eons", func(): main.replay_film())
	r.focus_mode = Control.FOCUS_NONE
	hist.add_child(r)
	add_child(hist)
	add_child(UiTheme.note("The planet is locked: its continents, orbit, day, tilt, moon, water and air stay as you left them. Watching is always allowed; the people answer the weather, not you."))


func update(state: Dictionary) -> void:
	var sp: Dictionary = state.get("species", {})
	var so: Dictionary = state.get("society", {})
	var rules: Dictionary = SimCore.society_rules()
	var named: String = sp.get("name", "")
	_name.text = ("The " + named) if named != "" else "The first tool users"
	var ms: Array = state.get("eon", {}).get("milestones", [])
	var where: String = ms[4]["where"] if ms.size() >= 5 else ""
	var age: float = state.get("time_years", 0.0) - sp.get("emerged_years", 0.0)
	_home.text = "Homeland: %s, within %d km. %s" % [where, int(sp.get("region_km", 350.0)),
		("They have just appeared." if age < 1.0 / 24.0 else "%s since they appeared." % _sentence(_years(age)))]
	_view_button.text = "Planet view (G)" if main.region_view.active else "Homeland view (G)"

	var mana: float = so.get("mana", 0.0)
	_mana.text = "%d" % int(mana)
	var first: float = so.get("first_harvest_years", -1.0)
	if first < 0.0:
		_mana_note.text = "Mana flows from the history your world makes. The society's first harvest will earn %d." % int(rules["first_harvest_mana"])
	else:
		_mana_note.text = "The first harvest earned %d: history has begun. (Later harvests earn nothing more in this prototype.)" % int(rules["first_harvest_mana"])
	_rain_button.disabled = mana < float(rules["rain_cost"])
	_rain_button.set_pressed_no_signal(main.rain_armed)
	if main.rain_armed:
		_rain_note.text = main.rain_preview_text()
	else:
		_rain_note.text = "A year of rain over one region: up to %d mm more at the centre, less toward the edge, nothing past %d km. Pick it, then click the land." % [
			int(rules["rain_peak_mm"]), int(rules["rain_radius_km"])]
		if mana < float(rules["rain_cost"]):
			_rain_note.text += " Not enough mana now."

	_plain.text = "%s: %d mm of rain in a normal year. Wild grain there needs about %d mm to seed a harvest worth storing; a wet year, or your rain, could bring one." % [
		_sentence(sp.get("plain_where", "")), int(sp.get("plain_rain_mm", 0.0)), int(sp.get("grain_need_mm", 0.0))]
	var harvests: Array = so.get("harvests", [])
	var lines := []
	if first >= 0.0:
		lines.append("First harvest: year %d." % int(round(first - sp.get("emerged_years", 0.0))))
	if not harvests.is_empty():
		var h: Dictionary = harvests[-1]
		var rain := float(h["natural_mm"]) + float(h["player_mm"])
		lines.append("Last year (year %d): %d mm on the plain%s, against %d needed: %s." % [int(h["year_index"]) + 1, int(rain),
			(" (%d of it yours)" % int(h["player_mm"])) if float(h["player_mm"]) >= 1.0 else "", int(h["need_mm"]),
			"a harvest" if h["bountiful"] else "too thin to store"])
	var next: float = so.get("next_harvest_years", 0.0) - state.get("time_years", 0.0)
	lines.append("Next harvest in %s." % _years(maxf(next, 0.0)))
	_harvest.text = " ".join(lines)

	var circ: Array = sp.get("circumstances", [])
	var key := str(circ.size()) + named
	if key != _why_key:
		_why_key = key
		for c in _why.get_children():
			c.queue_free()
		for c in circ:
			var title := Label.new()
			title.text = ("+  " if c.get("advantage", true) else "–  ") + String(c["title"]) + ("   (your choice)" if c.get("your_choice", false) else "")
			title.add_theme_color_override("font_color", Color(0.62, 0.90, 0.70) if c.get("advantage", true) else UiTheme.WARN)
			_why.add_child(title)
			_why.add_child(UiTheme.note(c["text"]))


static func _years(y: float) -> String:
	if y >= 2.0:
		return "%d years" % int(floor(y))
	if y >= 1.0:
		return "a year"
	var months := int(round(y * 12.0))
	return "%d months" % months if months != 1 else "a month"


static func _sentence(text: String) -> String:
	return text.substr(0, 1).to_upper() + text.substr(1) if text != "" else text
