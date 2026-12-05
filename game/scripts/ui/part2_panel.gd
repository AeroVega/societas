# Part 2's side panel (sprints 5 and 6): the people and their scoreboard,
# what to watch, mana and what earns it, the two weather tools with their
# previews, and how often time stops. Every number comes from the core's
# state; this only lays it out in plain words.
class_name Part2Panel
extends VBoxContainer

const SEASON_NAMES := ["sowing", "growing", "harvest", "lean season"]
const STAGE_NAMES := ["signs", "warning", "hunger", "over"]

var main: Node
var _name: Label
var _home: Label
var _view_button: Button
var _dials: Dictionary = {}       # name -> [value label, note label]
var _people_note: Label
var _watch: VBoxContainer
var _watch_key := ""
var _watch_shape := ""
var _watch_ms := 0
var _mana: Label
var _mana_note: Label
var _tool_buttons: Array[Button] = []
var _tool_note: Label
var _attention: OptionButton
var _why: VBoxContainer
var _why_key := ""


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

	# The people's scoreboard: three dials, each saying what it measures here.
	add_child(UiTheme.heading("The people"))
	_people_note = UiTheme.note("")
	add_child(_people_note)
	for d in [["population", "Population", "How many people the land now feeds."],
			["poorest", "Prosperity of the poorest", "The food the worst-off place has for the year ahead, as a share of what it needs."],
			["happiness", "Happiness", "How secure food has been: the share of the last five years they ate their fill."]]:
		var line := HBoxContainer.new()
		var title := Label.new()
		title.text = d[1]
		title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		line.add_child(title)
		var value := Label.new()
		value.add_theme_color_override("font_color", UiTheme.VALUE)
		value.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 4)
		line.add_child(value)
		add_child(line)
		var note := UiTheme.note(d[2])
		add_child(note)
		_dials[d[0]] = [value, note]

	add_child(UiTheme.heading("What to watch"))
	_watch = VBoxContainer.new()
	_watch.add_theme_constant_override("separation", 4)
	add_child(_watch)

	add_child(UiTheme.heading("Mana"))
	_mana = Label.new()
	_mana.add_theme_font_size_override("font_size", 24)
	_mana.add_theme_color_override("font_color", UiTheme.VALUE)
	add_child(_mana)
	_mana_note = UiTheme.note("")
	add_child(_mana_note)

	add_child(UiTheme.heading("The weather"))
	var tools: Array = SimCore.society_rules()["tools"]
	var trow := HBoxContainer.new()
	for i in tools.size():
		var t: Dictionary = tools[i]
		var key := "R" if i == 0 else "C"
		var b := UiTheme.button("%s (%s): %d" % [t["name"], key, int(t["cost"])], func(): main.set_tool(i if main.weather_tool != i else -1), true)
		b.focus_mode = Control.FOCUS_NONE
		b.custom_minimum_size = Vector2(0, 34)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		trow.add_child(b)
		_tool_buttons.append(b)
	add_child(trow)
	_tool_note = UiTheme.note("")
	add_child(_tool_note)

	add_child(UiTheme.heading("Time"))
	var arow := HBoxContainer.new()
	var al := Label.new()
	al.text = "Stop time"
	arow.add_child(al)
	_attention = OptionButton.new()
	for n in Game.ATTENTION_NAMES:
		_attention.add_item(n)
	_attention.focus_mode = Control.FOCUS_NONE
	_attention.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_attention.item_selected.connect(func(i): Game.set_setting("attention", i))
	arow.add_child(_attention)
	add_child(arow)
	var next := UiTheme.button("Fast forward to the next event (F)", func(): main.run_to_event())
	next.focus_mode = Control.FOCUS_NONE
	add_child(next)

	var hist := HBoxContainer.new()
	var h := UiTheme.button("History (Y)", func(): main.toggle_history())
	h.focus_mode = Control.FOCUS_NONE
	hist.add_child(h)
	var r := UiTheme.button("Replay the eons", func(): main.replay_film())
	r.focus_mode = Control.FOCUS_NONE
	hist.add_child(r)
	add_child(hist)

	add_child(UiTheme.heading("Why here"))
	_why = VBoxContainer.new()
	_why.add_theme_constant_override("separation", 4)
	add_child(_why)
	add_child(UiTheme.note("The planet is locked: its continents, orbit, day, tilt, moon, water and air stay as you left them. The people answer the weather, not you; they never learn you are there."))


var _update_ms := 0


# `now`: at once (a tool picked, a pause); otherwise, while time runs, the
# words follow at most five times a second.
func update(state: Dictionary, now := false) -> void:
	if not now and not state.get("paused", false) and Time.get_ticks_msec() - _update_ms < 200:
		return
	_update_ms = Time.get_ticks_msec()
	var sp: Dictionary = state.get("species", {})
	var so: Dictionary = state.get("society", {})
	var named: String = sp.get("name", "")
	_name.text = ("The " + named) if named != "" else "The first tool users"
	var t: float = state.get("time_years", 0.0)
	var age: float = t - sp.get("emerged_years", 0.0)
	var season: int = so.get("season_of_year", 0)
	var farmers := 0
	for g in so.get("groups", []):
		farmers += 1 if g.get("farming", false) else 0
	var all_groups: int = so.get("groups", []).size()
	var way := "Farmers" if farmers == all_groups and farmers > 0 else ("Foragers" if farmers == 0 else "Farmers and foragers")
	_home.text = "%s. Year %d since they appeared; the %s. They know the land within %s km." % [
		way, int(floor(age)) + 1, SEASON_NAMES[clampi(season, 0, 3)], _num(so.get("known_km", 350.0))]
	_view_button.text = "Planet view (G)" if main.region_view.active else "Homeland view (G)"

	# The dials.
	var groups: Array = so.get("groups", [])
	var score: Dictionary = so.get("score", {})
	var farming := 0
	for g in groups:
		farming += 1 if g.get("farming", false) else 0
	_dials["population"][0].text = _num(score.get("population", 0.0))
	_dials["poorest"][0].text = "%d%%" % int(round(float(score.get("poorest", 1.0)) * 100.0))
	_dials["happiness"][0].text = "%d%%" % int(round(float(score.get("happiness", 1.0)) * 100.0))
	_people_note.text = "%d %s: %d %s, %d %s." % [groups.size(), "place" if groups.size() == 1 else "places",
		farming, "village" if farming == 1 else "villages", groups.size() - farming,
		"band of foragers" if groups.size() - farming == 1 else "bands of foragers"]

	_update_watch(state)

	# Mana and what earns it.
	var mana: float = so.get("mana", 0.0)
	_mana.text = "%d" % int(mana)
	_mana_note.text = _mana_text(so)
	var tools: Array = SimCore.society_rules()["tools"]
	for i in _tool_buttons.size():
		_tool_buttons[i].disabled = mana < float(tools[i]["cost"])
		_tool_buttons[i].set_pressed_no_signal(main.weather_tool == i)
	if main.weather_tool >= 0:
		_tool_note.text = main.tool_preview_text()
	else:
		_tool_note.text = "Pick a tool, point at the land and read what it would do before you click. Rain waters fields and swells rivers downstream; too much floods them. Clear skies hold back the rain and bring sun: they bring a flood down, and can parch the fields."
		if mana < float(tools[1]["cost"]):
			_tool_note.text += " Not enough mana now."
	_attention.select(clampi(int(Game.settings.get("attention", Game.ATTENTION_DEFAULT)), 0, Game.ATTENTION_NAMES.size() - 1))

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


# Problems first (hunger, then warnings, then signs); with none, the next
# thing worth watching.
func _update_watch(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	# Warnings and hunger, each on its own; mere signs, counted.
	var open: Array = []
	var signs := 0
	for p in so.get("problems", []):
		if int(p["stage"]) == 1 or int(p["stage"]) == 2:
			open.append(p)
		elif int(p["stage"]) == 0:
			signs += 1
	open.sort_custom(func(a, b): return int(a["stage"]) > int(b["stage"]) or (int(a["stage"]) == int(b["stage"]) and float(a["people"]) > float(b["people"])))
	# What is open, and at which stage: shown at once. The words (which move
	# with every season) at most once a second.
	var shape := ""
	for p in open:
		shape += "%d:%d:%d|" % [p["id"], p["stage"], mini(int(p.get("quiet", 0)), 1)]
	var key := shape
	for p in open:
		key += String(p["cause"])
	var calm := _calm_text(state) if open.is_empty() else ""
	if signs > 0:
		calm += (" " if calm != "" else "") + "Signs of a thin year ahead in %d %s: watch the land there pale." % [signs, "place" if signs == 1 else "places"]
	key += calm
	if key == _watch_key:
		return
	if shape == _watch_shape and Time.get_ticks_msec() - _watch_ms < 1000 and not state.get("paused", false):
		return
	_watch_key = key
	_watch_shape = shape
	_watch_ms = Time.get_ticks_msec()
	for c in _watch.get_children():
		c.queue_free()
	if open.is_empty():
		_watch.add_child(UiTheme.note(calm))
		return
	if signs > 0:
		_watch.add_child(UiTheme.note("Signs of a thin year ahead in %d more %s." % [signs, "place" if signs == 1 else "places"]))
	for p in open.slice(0, 4):
		var stage: int = p["stage"]
		var easing: bool = int(p.get("quiet", 0)) > 0
		var head := HBoxContainer.new()
		var title := Label.new()
		title.text = "%s: %s" % ["Easing" if easing else STAGE_NAMES[stage].capitalize(), _title_of(p)]
		title.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		title.add_theme_color_override("font_color", UiTheme.TEXT if easing else (UiTheme.WARN if stage == 1 else Color(0.95, 0.42, 0.35)))
		head.add_child(title)
		var dir: Vector3 = p["direction"]
		var show := UiTheme.button("Show", func(): main.show_problem(dir))
		show.focus_mode = Control.FOCUS_NONE
		head.add_child(show)
		_watch.add_child(head)
		if easing:
			_watch.add_child(UiTheme.note("No one there is at risk now. It stays in view for a year, in case it comes back."))
			continue
		_watch.add_child(UiTheme.note(String(p["cause"])))
		if stage >= 1:
			_watch.add_child(UiTheme.note("%s people at risk, with food for %s ahead. %s" % [
				_num(p["people"]), _months(float(p["food_year"])), String(p["advice"])]))


func _title_of(p: Dictionary) -> String:
	var place: String = p.get("place", "")
	match int(p["kind"]):
		0:
			return "a dry year at " + place
		1:
			return "flood at " + place
		2:
			return "a cold year at " + place
		_:
			return "too many for their land at " + place


# Nothing threatens them now: what to keep an eye on.
func _calm_text(state: Dictionary) -> String:
	var so: Dictionary = state.get("society", {})
	var groups: Array = so.get("groups", [])
	if groups.is_empty():
		return ""
	var worst: Dictionary = groups[0]
	for g in groups:
		if float(g["food_year"]) < float(worst["food_year"]):
			worst = g
	var text := "No warnings now. The thinnest year ahead is at %s: food for %s." % [
		String(worst["place"]), _months(float(worst["food_year"]))]
	if not so.get("cultivation", false):
		var sp: Dictionary = state.get("species", {})
		text += " Watch %s: a wet year there, or your rain, could bring a harvest of wild grain and teach them to sow." % String(sp.get("plain_where", "the dry plain"))
	return text


func _mana_text(so: Dictionary) -> String:
	var earned: int = int(so.get("earned", 0))
	var rules: Dictionary = SimCore.society_rules()
	var next: Array = []
	var triggers: Array = rules["triggers"]
	for i in triggers.size():
		if (earned >> i) & 1 == 0:
			next.append("%s (+%d)" % [String(triggers[i]["title"]).to_lower(), int(triggers[i]["mana"])])
	var text := "Mana comes from moments in their history, never from you."
	if not next.is_empty():
		text += " Still to come: " + ", ".join(next.slice(0, 4)) + "."
	text += " Hard times lived through and generations without hunger earn a little more."
	return text


static func _num(v) -> String:
	var n := int(round(float(v)))
	var s := str(absi(n))
	var out := ""
	while s.length() > 3:
		out = "," + s.substr(s.length() - 3) + out
		s = s.substr(0, s.length() - 3)
	return ("-" if n < 0 else "") + s + out


static func _months(food_year: float) -> String:
	var m := int(round(maxf(food_year, 0.0) * 12.0))
	if m >= 24:
		return "%d years" % int(round(food_year))
	if m == 12:
		return "a year"
	return "%d %s" % [m, "month" if m == 1 else "months"]
