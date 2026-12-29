# A season is a mark on the river. The native simulation owns the history,
# including the seasons that passed between two rendered frames.
extends VBoxContainer

const GOLD := Color("ffd38c")
const MISSED := Color("ff907b")
const TERMS := [
	"Every group eats at least 90% of its ration",
	"At least one village stands",
	"Population is at least 2% above today's count",
]
var main: Node
var _art := Control.new()
var _intro := UiTheme.note("")
var _buttons: Array[Button] = []
var _terms: Array[Label] = []
var _report := UiTheme.note("")
var _find: Button
var _next := VBoxContainer.new()     # what would help there now, by the simulation's own forecasts
var _place := Vector3.ZERO
var _history := {}
var _last_season := -1
var _selection := -1
var _board := VBoxContainer.new()
var _board_summary := UiTheme.note("")
var _offer_cards: Array[VBoxContainer] = []
var _active_location: Button
var _challenge_state := {}
# Nothing here starts on its first press: it shows where things stand and what it asks, and then it may be taken on.
var _offer_open := -1     # the challenge read closely (its id)
var _promise_open := -1   # and the promise
var _promise_cards: Array[VBoxContainer] = []


func setup(game: Node) -> void:
	main = game
	add_theme_constant_override("separation", 8)
	add_child(_board)
	_board.add_theme_constant_override("separation", 10)
	_board.add_child(_board_summary)
	_active_location = UiTheme.button("Visit challenge", func():
		main.show_problem(_challenge_state.active.direction))
	_board.add_child(_active_location)
	for i in 3:
		var ground := PanelContainer.new()
		ground.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 12, UiTheme.LINE_FAINT))
		var card := VBoxContainer.new()
		ground.add_child(card)
		card.add_child(UiTheme.heading(""))
		card.add_child(UiTheme.note(""))
		var actions := HBoxContainer.new()
		actions.add_child(UiTheme.button("Visit", func():
			main.show_problem(_challenge_state.offers[i].direction)))
		actions.add_child(UiTheme.button("Look closer", func(): _look(int(_challenge_state.offers[i].id))))
		card.add_child(actions)
		var closer := VBoxContainer.new()
		closer.add_child(UiTheme.note(""))
		closer.add_child(ShellTheme.button("Take it on", func():
			main.sim.accept_challenge(_challenge_state.offers[i].id), "PrimaryButton"))
		card.add_child(closer)
		_board.add_child(ground)
		_offer_cards.append(card)
	var gap := Control.new()
	gap.custom_minimum_size.y = 8
	add_child(gap)
	add_child(UiTheme.heading("Five-year promises"))
	_art.custom_minimum_size = Vector2(304, 78)
	_art.draw.connect(_draw_land)
	add_child(_art)
	add_child(_intro)
	for i in TERMS.size():
		var button := UiTheme.button("", func(): _consider(i))
		button.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_buttons.append(button)
		add_child(button)
		var term := UiTheme.note("")
		_terms.append(term)
		add_child(term)
		var card := VBoxContainer.new()
		card.add_child(UiTheme.note(""))
		card.add_child(ShellTheme.button("Make this promise", func():
			_promise_open = -1
			main.sim.make_promise(i), "PrimaryButton"))
		card.hide()
		_promise_cards.append(card)
		add_child(card)
	_report.add_theme_color_override("font_color", UiTheme.TEXT)
	add_child(_report)
	_find = UiTheme.button("", func(): main.show_problem(_place))
	add_child(_find)
	_next.add_theme_constant_override("separation", 6)
	add_child(_next)
	var step := UiTheme.button("Next season   ›", func(): main.sim.run_until(TimeNote.SEASON))
	step.tooltip_text = "Time runs to the end of this season, then stops."
	add_child(step)


# Read one challenge closely, or close it again.
func _look(id: int) -> void:
	_offer_open = -1 if _offer_open == id else id
	_show_offers()


func _show_offers() -> void:
	for i in mini(_offer_cards.size(), _challenge_state.offers.size()):
		var offer: Dictionary = _challenge_state.offers[i]
		var on := int(offer.id) == _offer_open
		var card := _offer_cards[i]
		(card.get_child(2).get_child(1) as Button).text = "Not now" if on else "Look closer"
		card.get_child(3).visible = on
		var credit := "" if offer.get("witness", false) else "Their success counts even without your help. "
		(card.get_child(3).get_child(0) as Label).text = "%s\n%sCounting starts when you take it on. Missing it costs nothing. While it runs, no other can be taken." % [offer.standing, credit]


func _consider(i: int) -> void:
	_promise_open = -1 if _promise_open == i else i
	_show_promise(main.state.society)


# Where the promise stands today, before it is made.
func _show_promise(so: Dictionary) -> void:
	for i in _promise_cards.size():
		_promise_cards[i].visible = i == _promise_open and _buttons[i].visible and not _buttons[i].disabled
	if _promise_open < 0:
		return
	var today := ""
	match _promise_open:
		0:
			var short_of: int = main.groups().filter(func(g): return float(g.hunger) > 0.1).size()
			today = "Today every group eats its ration." if short_of == 0 else "Today %s less than nine tenths of a ration." % Part2Hud.count(short_of, "group eats", "groups eat")
			var at_risk: int = main.groups().filter(_food_warning).size()
			today += " %s a food warning or crisis." % Part2Hud.count(at_risk, "community faces", "communities face")
		1:
			today = "Today %s." % Part2Hud.count(main.groups().filter(func(g): return int(g.home) == 3).size(), "village stands", "villages stand")
		2:
			today = "Today there are %s people. It asks for %s." % [Part2Hud.num(so.population), Part2Hud.num(ceilf(float(so.population) * 1.02))]
	(_promise_cards[_promise_open].get_child(0) as Label).text = today + " It is counted for the next %s, and can be tried once." % ShellPage.seasons(int(so.promises.duration))


func _food_warning(group: Dictionary) -> bool:
	return int(group.trouble_stage) in [1, 2]  # Warning or Crisis


func refresh(so: Dictionary, force := false) -> void:
	_refresh_challenges(so.get("challenges", {}))
	var p: Dictionary = so.get("promises", {})
	if p.is_empty():
		return
	var current := int(p.current)
	if not force and _last_season == so.season and _selection == current:
		return
	_last_season = so.season
	_selection = current
	_history = p
	_art.queue_redraw()
	var active: bool = current >= 0 and p.elapsed < p.duration
	var offer := "One attempt each. Take %d mana now. Earn %d more if you keep your word and your weather adds a month of food for one person after losses." % [p.gift, p.gift]
	_intro.text = "Each promise offers %d Acumen. " % so.acumen_reward + offer
	if active:
		_intro.text = "%s left   ·   Gold dots count. Slashes missed." % ShellPage.seasons(p.duration - p.elapsed)
	for i in _buttons.size():
		var v: Dictionary = p.choices[i]
		var button := _buttons[i]
		button.visible = not active or current == i
		button.disabled = active or v.tried or so.group_count == 0
		button.tooltip_text = ("Already running this promise." if active else ("Each promise can only be attempted once." if v.tried else ("Needs at least one living community." if so.group_count == 0 else "Click to take on this promise.")))
		button.text = "Promise: " + str(v.name)
		_terms[i].visible = button.visible
		_terms[i].text = "%s for %d of %d seasons." % [TERMS[i], v.goal, p.duration]
		if i == 0 and (not v.tried or active):
			_terms[i].text += " For Acumen, target a food warning or crisis with weather. Cast and meet the goal within these 20 seasons."
		if v.tried:
			var status := "Kept" if v.kept else "Broken"
			if active:
				status = "%d / %d" % [v.hits, v.goal]
			button.text = "%s   ·   %s" % [v.name, status]
			button.add_theme_color_override("font_disabled_color", GOLD if active or v.kept else MISSED)
			if not active:
				_terms[i].text = "%d of %d needed   ·   Weather %+.2f person-months" % [v.hits, v.goal, v.food]
	if active:
		var v: Dictionary = p.choices[current]
		if v.hits >= v.goal:
			_intro.text = "Goal reached. Keep them alive for %s." % Part2Hud.count(p.duration - p.elapsed, "more season")
		elif v.goal - v.hits > p.duration - p.elapsed:
			_intro.text = "Too many seasons missed. The people still need you."
		if current == 0 and p.bread_rescue.is_empty():
			_intro.text += "\nA rescue is still needed for %d Acumen." % so.acumen_reward
		else:
			if current == 0:
				_intro.text += "\n" + str(p.bread_rescue)
			_intro.text += "\nKeep it for %d Acumen." % so.acumen_reward
		_intro.text += "\nWeather %+.2f person-months   /   Need +1 for the %d mana bonus." % [v.food, p.gift]
	if not active and current >= 0:
		var last: Dictionary = p.choices[current]
		_intro.text = "%s   ·   %s" % [last.name, "+%d mana earned" % p.gift if last.bonus else "No weather bonus"]
		if current == 0 and last.kept and p.bread_rescue.is_empty():
			_intro.text += "  ·  Kept without a rescue. No Acumen earned."
		elif last.kept:
			_intro.text += "  ·  %d Acumen available" % so.acumen
		if _buttons.any(func(b): return not b.disabled):
			_intro.text += "\n" + offer
	_show_promise(so)
	_report.visible = active and so.group_count > 0
	_find.visible = _report.visible
	ShellTheme.empty(_next)
	if not _report.visible:
		return
	var candidates: Array = main.groups()
	var rescue := false
	if current == 0 and p.bread_rescue.is_empty():
		var at_risk := candidates.filter(_food_warning)
		if not at_risk.is_empty():
			candidates = at_risk
			rescue = true
	var group: Dictionary = candidates[0]
	for g in candidates:
		if (current == 1 and g.home > group.home) or (current != 1 and g.stores_years < group.stores_years):
			group = g
	_place = group.direction
	_find.text = "Find the lowest food reserves"
	var advice := ""
	if current == 1:
		_find.text = ["", "Find a band", "Find a camp", "Find a village"][group.home]
		advice = "Watch for a hearth and a food cache. Reliable food and shelter let a camp become a village."
	elif current == 2:
		_terms[2].text = "At least %s people for %d seasons. Today there are %s." % [Part2Hud.num(p.target), p.choices[2].goal, Part2Hud.num(so.population)]
		advice = "Growth needs food. Look for land where a new river course could support more mouths."
	else:
		if rescue:
			_find.text = "Find a community at risk"
		_advise(group, rescue)
		return
	_report.text = "%s\n%s in store for %s people. %s" % [GameShell.name_of(group), Part2Hud.months(group.stores_years), Part2Hud.num(group.population), advice]


# The lowest reserves, and what would add to them: rain only where its own forecast says so (SimCore.food_advice).
func _advise(group: Dictionary, rescue: bool) -> void:
	var a: Dictionary = main.sim.food_advice(int(group.id))
	if not a.get("valid", false):
		_report.text = "%s\n%s in store for %s people." % [GameShell.name_of(group), Part2Hud.months(group.stores_years), Part2Hud.num(group.population)]
		return
	var standing := "Food at risk." if rescue else "The lowest reserves of all."
	_report.text = "%s, %s people. %s\n%s" % [GameShell.name_of(group), Part2Hud.num(group.population), standing, a.say]
	if a.rain_helps:
		_next.add_child(ShellPage.choice("Preview rain here", "See who loses water downwind before you spend" if a.rain_affordable else "Not enough Mana yet",
			"" if main.free_play() else "%s Mana" % Part2Hud.mana_price(float(a.rain_cost)), func(): main.choose_weather(0, int(group.id)),
			ShellTheme.MANA if a.rain_affordable else ShellTheme.LOSS))
	elif a.has("other"):
		var plan: Dictionary = a.other
		var site := {"direction": group.direction, "place": String(group.place)}
		_next.add_child(ShellPage.choice(ShellPage.deed(String(plan["name"]), String(group.place)), load("res://scripts/ui/shell/place_page.gd").expected(plan),
			"" if main.free_play() else "%s Mana" % Part2Hud.mana_price(float(plan["cost"])), func():
				main.ui.shell.open("plan", {"plan": plan, "direction": site["direction"], "group": int(group.id), "place": site["place"]}),
			ShellTheme.MANA if plan["affordable"] else ShellTheme.LOSS))


func _refresh_challenges(board: Dictionary) -> void:
	_board.visible = not board.is_empty()
	if board.is_empty() or board == _challenge_state:
		return
	_challenge_state = board
	var active: Dictionary = board.active
	var last: Dictionary = board.last
	_active_location.visible = not active.is_empty()
	if not active.is_empty():
		_board_summary.text = "%s · %s\n%s\n%d of %d seasons counted · %d left" % [
			active.title, active.target, _challenge_goal(active), board.hits, active.goal,
			active.seasons - board.elapsed]
	elif not last.is_empty():
		_board_summary.text = "%s · %s" % [last.title, "Kept · " + _challenge_reward(last) if board.kept else "Ended"]
	elif board.offers.is_empty():
		_board_summary.text = "No challenges are available this season."
	else:
		_board_summary.text = ""
	_board_summary.visible = not _board_summary.text.is_empty()
	for i in _offer_cards.size():
		var card := _offer_cards[i]
		(card.get_parent() as Control).visible = active.is_empty() and i < board.offers.size()
		if not (card.get_parent() as Control).visible:
			continue
		var offer: Dictionary = board.offers[i]
		card.get_child(0).text = offer.title
		card.get_child(1).text = "%s\n%s\n%s. The offer stands for %s." % [
			offer.target, _challenge_goal(offer), _challenge_reward(offer), ShellPage.seasons(offer.expires)]
	_show_offers()


static func _challenge_goal(offer: Dictionary) -> String:
	if offer.get("witness", false):
		return "%s within %d seasons. Keep the place in view at regional zoom when it happens." % [offer.condition, offer.seasons]
	return "%s for %d of %d seasons, including the last." % [offer.condition, offer.goal, offer.seasons]


static func _challenge_reward(offer: Dictionary) -> String:
	var reward := "%d mana" % int(offer.mana)
	if offer.acumen > 0:
		reward += " + %d Acumen" % int(offer.acumen)
	return reward


func _draw_land() -> void:
	var w := _art.size.x
	_art.draw_rect(Rect2(0, 0, w, 78), Color("233345"))
	_art.draw_circle(Vector2(w * 0.66, 30), 25, Color("e59b62"))
	_art.draw_circle(Vector2(w * 0.66, 30), 19, GOLD)
	for layer in 3:
		var points := PackedVector2Array([Vector2(0, 78)])
		for j in 65:
			var t := j / 64.0
			var y := 27 + layer * 10 + 9 * sin(t * 7 + layer * 2) + 3 * sin(t * 23 - layer)
			points.append(Vector2(w * t, y))
		points.append(Vector2(w, 78))
		_art.draw_colored_polygon(points, [Color("946056"), Color("405766"), Color("182631")][layer])
	_art.draw_colored_polygon(PackedVector2Array([Vector2(w * 0.66, 38), Vector2(w * 0.54, 44),
		Vector2(w * 0.61, 49), Vector2(w * 0.24, 78), Vector2(w * 0.51, 78),
		Vector2(w * 0.64, 49), Vector2(w * 0.56, 44)]), Color("88acb4"))
	if _selection < 0:
		return
	var bits := int(_history.choices[_selection].bits)
	for i in int(_history.duration):
		var x := 12 + (w - 24) * (i + floori(i / 4.0) * 0.5) / 21.0
		var pos := Vector2(x, 66)
		_art.draw_circle(pos, 5, Color("101924"))
		if i >= _history.elapsed:
			_art.draw_circle(pos, 3, UiTheme.MUTED, false, 1.0, true)
		elif bits & (1 << i):
			_art.draw_circle(pos, 4, GOLD, true, -1, true)
		else:
			_art.draw_line(pos - Vector2(3, -3), pos + Vector2(3, -3), MISSED, 2, true)
