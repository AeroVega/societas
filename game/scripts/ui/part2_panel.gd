# Part 2's side panel (sprints 5 and 6): the people and their scoreboard,
# what to watch, mana and what earns it, the two weather tools with their
# previews, and how often time stops. Every number comes from the core's
# state; this only lays it out in plain words. Sprint 7: the peoples, each
# with its way of life and its own dials (and a name the player may
# change), what passes between them, the stories they tell, and the river
# tool.
class_name Part2Panel
extends VBoxContainer

const SEASON_NAMES := ["sowing", "growing", "harvest", "lean season"]
const STAGE_NAMES := ["signs", "warning", "hunger", "over"]

var main: Node
var _name: Label
var _home: Label
var _view_button: Button
var _dials: Dictionary = {}       # name -> [value label, note label]
var _dials_heading: Label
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
var _peoples: VBoxContainer
var _peoples_key := ""
var _people_rows := {}            # people id -> [nums label, way label]
var _between: VBoxContainer
var _between_key := ""
var _stories: VBoxContainer
var _stories_key := ""
var _renaming := -1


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
	_dials_heading = UiTheme.heading("The people")
	add_child(_dials_heading)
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
	# Sprint 7: the peoples, what passes between them, and their stories.
	_peoples = VBoxContainer.new()
	_peoples.add_theme_constant_override("separation", 3)
	add_child(_peoples)
	_between = VBoxContainer.new()
	_between.add_theme_constant_override("separation", 3)
	add_child(_between)
	_stories = VBoxContainer.new()
	_stories.add_theme_constant_override("separation", 3)
	add_child(_stories)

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
	# Sprint 7: the first power over the land.
	var river := UiTheme.button("Move a river (W): %d" % int(SimCore.society_rules()["river"]["cost"]), func(): main.set_tool(main.RIVER_TOOL if main.weather_tool != main.RIVER_TOOL else -1), true)
	river.focus_mode = Control.FOCUS_NONE
	river.custom_minimum_size = Vector2(0, 34)
	add_child(river)
	_tool_buttons.append(river)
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
	var ch := UiTheme.button("Chronicles (L)", func(): main.toggle_chronicles())
	ch.focus_mode = Control.FOCUS_NONE
	hist.add_child(ch)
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
	# At the faster speeds the words change faster than anyone reads them: three times a second.
	var every := 200 if int(state.get("speed_index", 1)) <= 1 else 350
	if not now and not state.get("paused", false) and Time.get_ticks_msec() - _update_ms < every:
		return
	_update_ms = Time.get_ticks_msec()
	var sp: Dictionary = state.get("species", {})
	var so: Dictionary = state.get("society", {})
	var named: String = sp.get("name", "")
	var n_peoples: int = so.get("peoples", []).size()
	_name.text = ("The " + named) if named != "" else "The first tool users"
	if n_peoples > 1:
		_name.text = "The %s and their kin" % named if named != "" else "The first tool users and their kin"
	_dials_heading.text = "All %d peoples together" % n_peoples if n_peoples > 1 else "The people"
	var t: float = state.get("time_years", 0.0)
	var age: float = t - sp.get("emerged_years", 0.0)
	var season: int = so.get("season_of_year", 0)
	var farmers := 0
	for g in so.get("groups", []):
		farmers += 1 if g.get("farming", false) else 0
	var all_groups: int = so.get("groups", []).size()
	var herders := 0
	for g in so.get("groups", []):
		herders += 1 if int(g.get("way", 0)) == 2 else 0
	var way := "Farmers" if farmers == all_groups and farmers > 0 else ("Foragers" if farmers == 0 and herders == 0 else ("Farmers and herders" if farmers + herders == all_groups else "Farmers, herders and foragers" if herders > 0 else "Farmers and foragers"))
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
	var herding := 0
	for g in groups:
		herding += 1 if int(g.get("way", 0)) == 2 else 0
	var bands := groups.size() - farming - herding
	var kinds: Array = []
	if farming > 0:
		kinds.append("%d %s" % [farming, "village" if farming == 1 else "villages"])
	if herding > 0:
		kinds.append("%d %s" % [herding, "herders' camp" if herding == 1 else "herders' camps"])
	if bands > 0:
		kinds.append("%d %s" % [bands, "band of foragers" if bands == 1 else "bands of foragers"])
	_people_note.text = "%d %s: %s." % [groups.size(), "place" if groups.size() == 1 else "places", ", ".join(kinds)]

	_update_watch(state)

	# Mana and what earns it.
	var mana: float = so.get("mana", 0.0)
	_mana.text = "%d" % int(mana)
	_mana_note.text = _mana_text(so)
	for i in _tool_buttons.size():
		_tool_buttons[i].disabled = mana < main.tool_cost(i)
		_tool_buttons[i].set_pressed_no_signal(main.weather_tool == i)
	var tools: Array = SimCore.society_rules()["tools"]
	_update_peoples(state)
	if main.weather_tool >= 0:
		_tool_note.text = main.tool_preview_text()
	else:
		_tool_note.text = "Pick a tool, point at the land and read what it would do before you click. Rain waters fields and swells rivers downstream; too much floods them. Clear skies hold back the rain and bring sun: they bring a flood down, and can parch the fields. Moving a river gives its water to new land and takes it from the old: for good, and its consequences come later."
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


# --- Sprint 7: the peoples, what passes between them, their stories --------------------------

const WAY_NOTES := ["They hunt and gather.", "They live on fish and fowl from the water.", "They herd animals over the grass.", "They farm fields the rain waters.", "They farm the river's flood plain."]
const SHOWN_PEOPLES := 5  # the biggest, in full; the rest named in a line
const LEGEND := "On the land: each people's villages sit on a halo of its colour. A pale dashed line joins peoples that meet; an amber line with moving dots, peoples that trade; a red line, peoples that raid. A dark patch is a burned village, a grey one an abandoned village. An amber ring is a warning, a red ring hunger. After you move a river, its dry old bed shows in sand-coloured dashes. Pale stone footings on grey-green ground, with a path up from them, are an old village site: its people moved above the flood line after a flood they remember. Click one to read it."
const CONTACT_WORDS := ["meet, and keep apart", "trade", "raid each other"]


func _update_peoples(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var peoples: Array = so.get("peoples", [])
	# One people: the dials above say it all.
	var several := peoples.size() > 1
	var key := ""
	for p in peoples:
		key += "%d:%s|" % [p["id"], p["name"]]
	key += str(_renaming)
	if key != _peoples_key:
		_peoples_key = key
		_people_rows.clear()
		for c in _peoples.get_children():
			c.queue_free()
		if several:
			_peoples.add_child(UiTheme.heading("The peoples"))
			_peoples.add_child(UiTheme.note("Land that is hard to cross (mountains, desert, sea, or plain distance) sets groups apart; after a century apart they are a people of their own, living as their land lets them."))
			_peoples.add_child(UiTheme.note(LEGEND))
		var by_size: Array = peoples.duplicate()
		by_size.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
		var others: Array = []
		for i in by_size.size():
			if i >= SHOWN_PEOPLES:
				others.append(String(by_size[i]["name"]).trim_prefix("the ") + " (%s)" % _num(by_size[i]["population"]))
		for p in by_size.slice(0, SHOWN_PEOPLES):
			if not several:
				break
			var id: int = p["id"]
			var row := HBoxContainer.new()
			if _renaming == id:
				var edit := LineEdit.new()
				edit.text = String(p["name"]).trim_prefix("the ")
				edit.max_length = 40
				edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
				edit.text_submitted.connect(func(t):
					main.sim.rename_people(id, t)
					_renaming = -1
					_peoples_key = "")
				row.add_child(edit)
				edit.call_deferred("grab_focus")
			else:
				var name := Label.new()
				name.text = EonFilm._sentence(String(p["name"]))
				name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
				name.add_theme_color_override("font_color", SocietyView.people_colour(id).lightened(0.25))
				name.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
				row.add_child(name)
				var rename := UiTheme.button("Rename", func():
					_renaming = id
					_peoples_key = "")
				rename.focus_mode = Control.FOCUS_NONE
				row.add_child(rename)
				var dir: Vector3 = p.get("heart", p["direction"])
				var show := UiTheme.button("Show", func(): main.show_problem(dir))
				show.focus_mode = Control.FOCUS_NONE
				row.add_child(show)
			_peoples.add_child(row)
			var way := UiTheme.note("")
			_peoples.add_child(way)
			var nums := Label.new()
			nums.add_theme_color_override("font_color", UiTheme.VALUE)
			_peoples.add_child(nums)
			_people_rows[id] = [nums, way]
		if several and not others.is_empty():
			_peoples.add_child(UiTheme.note("Smaller peoples: " + ", ".join(others) + "."))
	for p in peoples:
		var row: Array = _people_rows.get(int(p["id"]), [])
		if row.is_empty():
			continue
		(row[0] as Label).text = "%s people in %d %s · poorest %d%% · happiness %d%%" % [_num(p["population"]), int(p["groups"]),
			"place" if int(p["groups"]) == 1 else "places", int(round(float(p["poorest"]) * 100.0)), int(round(float(p["happiness"]) * 100.0))]
		var salt := "Salt of their own." if p.get("salt", false) else ("Salt by trade." if p.get("salt_traded", false) else "No salt: their stores spoil.")
		var origin := ""
		if int(p.get("parent", -1)) >= 0:
			if String(p.get("barrier", "distance")) == "distance":
				origin = " Set apart by distance: they live far from where %s began." % p.get("origin", "")
			else:
				origin = " Set apart by %s on the way to where %s began." % [p.get("barrier", ""), p.get("origin", "")]
		(row[1] as Label).text = "%s: %s %s%s" % [EonFilm._sentence(String(p["way_name"])), WAY_NOTES[clampi(int(p["way"]), 0, 4)], salt, origin]
	_update_between(state)
	_update_stories(state)


func _update_between(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var contacts: Array = so.get("contacts", [])
	var names := {}
	for p in so.get("peoples", []):
		names[int(p["id"])] = String(p["name"])
	var lines: Array = []
	for c in contacts:
		if not c.get("current", true):
			continue
		var a: String = names.get(int(c["a"]), "?")
		var b: String = names.get(int(c["b"]), "?")
		var days := maxi(1, int(round(float(c["cost"]))))
		var line := "%s and %s %s, %d %s apart" % [EonFilm._sentence(a), b, CONTACT_WORDS[clampi(int(c["state"]), 0, 2)], days, "day" if days == 1 else "days"]
		var goods: Array = []
		if c.get("salt_ab", false):
			goods.append("salt to " + b)
		if c.get("salt_ba", false):
			goods.append("salt to " + a)
		var fab := float(c.get("food_ab", 0.0))
		var fba := float(c.get("food_ba", 0.0))
		if fab >= 1.0 and fba >= 1.0:
			goods.append("food both ways this year, most to " + (b if fab >= fba else a))
		elif fab >= 1.0:
			goods.append("food to " + b)
		elif fba >= 1.0:
			goods.append("food to " + a)
		if not goods.is_empty():
			line += ": " + ", ".join(goods)
		if int(c.get("threat", 0)) > 0:
			line += ". Hunger beside full stores: a raid may come"
		lines.append([line + ".", int(c["state"])])
	var key := str(lines)
	if key == _between_key:
		return
	_between_key = key
	for ch in _between.get_children():
		ch.queue_free()
	if lines.is_empty():
		return
	_between.add_child(UiTheme.heading("Between peoples"))
	for l in lines:
		var n := UiTheme.note(l[0])
		if int(l[1]) == 2:
			n.add_theme_color_override("font_color", Color(0.95, 0.50, 0.42))
		elif int(l[1]) == 1:
			n.add_theme_color_override("font_color", Color(1.0, 0.85, 0.50))
		_between.add_child(n)


func _update_stories(state: Dictionary) -> void:
	var myths: Array = state.get("society", {}).get("myths", [])
	var key := str(myths.size())
	for m in myths:
		key += "|%d:%d" % [m["id"], m["followers"]]
	if key == _stories_key:
		return
	_stories_key = key
	for ch in _stories.get_children():
		ch.queue_free()
	if myths.is_empty():
		return
	_stories.add_child(UiTheme.heading("Stories they tell"))
	var names := {}
	for p in state.get("society", {}).get("peoples", []):
		names[int(p["id"])] = String(p["name"])
	for m in myths.slice(maxi(0, myths.size() - 5)):
		var t := Label.new()
		t.text = "%s: %s" % [EonFilm._sentence(names.get(int(m["people"]), "")), m["title"]]
		t.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		t.add_theme_color_override("font_color", Color(0.85, 0.75, 1.0))
		_stories.add_child(t)
		_stories.add_child(UiTheme.note(String(m["effect"])))
