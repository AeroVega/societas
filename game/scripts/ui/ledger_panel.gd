# A Ledger for a Growing World: the ledger (F8 or K). A book across the screen
# with a page for each question a god would ask of a society that covers a
# continent: who the peoples are, where people live and how they fare, what
# moves along the busiest ways, who knows what and since when, and what has
# happened. Every row takes the camera to its place (and closes the book, so
# the map stays the centre); a star follows a place or a people in the
# outliner. The rows come from SimCore.ledger_book (main.ledger_book), built
# on a worker thread from the snapshot; the panel only sorts and draws.
class_name LedgerPanel
extends PanelContainer

const CENSUS_ROLL := 27         # the projects that open the last two (Acumen.NAMES)
const SETTLEMENT_ATLAS := 50
const TABS := ["Peoples", "Settlements", "Trade", "Knowledge", "Timeline", "Census", "Atlas"]
const TROUBLE := ["", "warned", "in crisis", "at war", "raided"]
const TROUBLE_COLOURS := [UiTheme.TEXT, UiTheme.WARN, Color(0.95, 0.36, 0.28), Color(1.0, 0.42, 0.32), Color(1.0, 0.55, 0.35)]
# Record kinds (sim/society.h RecordKind) as the timeline names them.
const KIND_WORDS := {0: "arrival", 1: "named", 2: "your act", 3: "trouble", 4: "harvest", 5: "mana", 6: "settled", 7: "moved",
	8: "milestone", 9: "a people", 10: "contact", 11: "trade", 12: "raid", 13: "story", 14: "your act", 15: "war",
	16: "your act", 17: "salt", 18: "survival", 19: "knowledge", 20: "the ground", 21: "settlement", 22: "a creature", 23: "weather"}

var main: Node
var tab := 0
var _tabs: TabBar
var _table: LedgerTable
var _summary: Label
var _search: LineEdit
var _year: Label
var _foot: Label
var _book := {}
var _record: Array = []
var _record_key := -1
var _columns_tab := -1
var _census := {}
var _atlas := {}


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	offset_left = 12
	offset_right = -12
	offset_top = 118
	offset_bottom = -12
	var bg := UiTheme._elevated_box(Color(UiTheme.PANEL_SOLID, 0.975), Color(UiTheme.ACCENT, 0.44), 6, 16, 12)
	add_theme_stylebox_override("panel", bg)
	GildedOrnament.decorate(self, "dialog")
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 8)
	add_child(col)
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 10)
	col.add_child(head)
	head.add_child(UiIcons.view("ledger", 22, UiTheme.ACCENT))
	var title := Label.new()
	title.text = "Ledger"
	ShellTheme.set_font_size(title, ShellTheme.TITLE)
	title.add_theme_font_override("font", ShellTheme.display())
	title.add_theme_color_override("font_color", ShellTheme.GOLD_TITLE)
	head.add_child(title)
	_year = Label.new()
	ShellTheme.set_font_size(_year, ShellTheme.BODY)
	_year.add_theme_color_override("font_color", ShellTheme.MUTED)
	head.add_child(_year)
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(spacer)
	_search = LineEdit.new()
	_search.placeholder_text = "Find by name"
	_search.custom_minimum_size.x = roundf(280.0 * ShellTheme.text_scale)
	_search.clear_button_enabled = true
	_search.text_changed.connect(func(t: String): _table.set_filter(t))
	head.add_child(_search)
	head.add_child(Controls.tip(UiIcons.button("close", "", toggle, "", 16.0), "Close the ledger ({ledger})"))
	_tabs = TabBar.new()
	for t in TABS:
		_tabs.add_tab(t)
	_tabs.tab_changed.connect(show_tab)
	col.add_child(_tabs)
	_summary = Label.new()
	_summary.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	ShellTheme.set_font_size(_summary, ShellTheme.BODY)
	_summary.add_theme_color_override("font_color", UiTheme.VALUE)
	col.add_child(_summary)
	_table = LedgerTable.new()
	_table.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_table.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	col.add_child(_table)
	_table.row_pressed.connect(_go)
	_table.row_visit.connect(_go)
	_table.row_followed.connect(_toggle_follow)
	_foot = Label.new()
	_foot.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	ShellTheme.set_font_size(_foot, ShellTheme.SMALL)
	_foot.add_theme_color_override("font_color", ShellTheme.MUTED)
	col.add_child(_foot)
	main.ledger_changed.connect(_on_rows)
	visible = false


func toggle() -> void:
	if UiMotion.is_shown(self):
		UiMotion.conceal(self, Vector2(0.5, 0.0))
	else:
		if main.ledger_book.is_empty():
			main.refresh_ledger_now()
		UiMotion.reveal(self, Vector2(0.5, 0.0))
		_on_rows()  # after it shows: hidden, it does no work


func show_tab(t: int) -> void:
	tab = clampi(t, 0, TABS.size() - 1)
	if _tabs.current_tab != tab:
		_tabs.current_tab = tab
	_on_rows()


func _on_rows() -> void:
	if not visible and not UiMotion.is_shown(self):
		return
	_book = main.ledger_book
	var census_available: bool = main.state.get("society", {}).get("census_season", -1) >= 0
	_tabs.set_tab_disabled(5, not census_available)
	_tabs.set_tab_tooltip(5, "" if census_available else _needs("a Census roll", CENSUS_ROLL))
	var atlas_available: bool = main.state.get("society", {}).get("atlas_season", -1) >= 0
	_tabs.set_tab_disabled(6, not atlas_available)
	_tabs.set_tab_tooltip(6, "" if atlas_available else _needs("a Settlement atlas", SETTLEMENT_ATLAS) + " Its first survey is made the season after.")
	if tab == 5:
		_census = main.sim.get_census()
	if tab == 6:
		_atlas = main.sim.get_atlas()
	if tab == 4:
		var key := int(main.state.get("society", {}).get("record_key", 0))
		if key != _record_key or _record.is_empty():
			_record_key = key
			_record = main.sim.get_record()
			_record.reverse()  # newest first
	if _columns_tab != tab:
		_columns_tab = tab
		_set_columns()
	_year.text = "Year %d" % Game.part2_year(float(_book.get("year", 0.0)))
	_search.custom_minimum_size.x = roundf(280.0 * ShellTheme.text_scale)
	_search.placeholder_text = "Search titles, details and causes" if tab == 4 else "Find by name"
	_foot.text = Controls.text("Click a heading to sort. Click a row to expand the full entry in place; use Go to map inside it to visit the place. ({ledger} or {cancel} to close)" if tab == 4 \
		else "Click a heading to sort, again to reverse. Click a row to go there; the star follows it in the list on the left. ({ledger} or {cancel} to close)")
	_table.set_rows(_rows())
	_summary.text = _summary_text()


# How a tab that is still closed is opened: its project, where that is found, and its price now.
func _needs(what: String, project: int) -> String:
	var costs: Array = main.state.get("society", {}).get("costs", [])
	var price := "" if main.free_play() or project >= costs.size() else ", for %d Acumen" % int(costs[project])
	return "Not open yet. It needs %s: take one on under World, Help a people%s." % [what, price]


func _rows() -> int:
	if tab == 4:
		return _record.size()
	if tab == 5:
		return int(_census.get("count", 0))
	if tab == 6:
		return _atlas.get("changes", []).size()
	return int(_book.get(["peoples", "places", "routes", "knowledge"][tab], {}).get("count", 0))


func _t(name: String) -> Dictionary:
	return _book.get(name, {})


# --- The pages ------------------------------------------------------------------------------

func _set_columns() -> void:
	var rules := SocietyLegend.rules()
	var practices: PackedStringArray = rules.get("practices", PackedStringArray())
	var shorts: PackedStringArray = rules.get("practice_short", PackedStringArray())
	var ways: PackedStringArray = rules.get("ways", PackedStringArray())
	var polities: PackedStringArray = rules.get("polities", PackedStringArray())
	var beliefs: PackedStringArray = rules.get("beliefs", PackedStringArray())
	var goods: PackedStringArray = rules.get("goods", PackedStringArray())
	match tab:
		0:
			_table.name_of = func(r): return String(_t("peoples").name[r])
			_table.is_followed = func(r): return main.follows(0, int(_t("peoples").id[r]))
			_table.set_columns([
				{"title": "People", "width": 190, "text": func(r): return Part2Hud.chip_name({"name": _t("peoples").name[r]}),
					"key": func(r): return Part2Hud.chip_name({"name": _t("peoples").name[r]}),
					"swatch": func(r): return Palette.PEOPLE[posmod(int(_t("peoples").id[r]), Palette.PEOPLE.size())]},
				_num_col("Population", 110, "peoples", "population", "Everyone, in all their places"),
				_growth_col("peoples"),
				{"title": "Places", "width": 220, "tip": "Their cities, towns, villages, and bands and herders' camps",
					"text": func(r): return _places_text(_t("peoples"), r),
					"key": func(r): return float(_t("peoples").cities[r] * 1000000 + _t("peoples").towns[r] * 1000 + _t("peoples").villages[r])},
				{"title": "Way of life", "width": 110, "text": func(r): return _word(ways, _t("peoples").way[r]).capitalize(), "key": func(r): return _word(ways, _t("peoples").way[r])},
				{"title": "Rule", "width": 150, "text": func(r): return _word(polities, _t("peoples").polity[r]).capitalize(), "key": func(r): return float(_t("peoples").polity[r]),
					"tip": "How they decide: bands, councils of elders, or a chief"},
				{"title": "Belief", "width": 230, "text": func(r): return _word(beliefs, _t("peoples").belief[r]) if int(_t("peoples").belief[r]) >= 0 else "—",
					"key": func(r): return _word(beliefs, _t("peoples").belief[r]), "tip": "Their strongest belief"},
				{"title": "Trade · raid · war", "width": 140, "right": true, "tip": "Peoples they trade with, raid or are at war with now",
					"text": func(r): return "%d · %d · %d" % [_t("peoples").trading[r], _t("peoples").raiding[r], _t("peoples").at_war[r]],
					"key": func(r): return float(_t("peoples").at_war[r] * 10000 + _t("peoples").raiding[r] * 100 + _t("peoples").trading[r]),
					"colour": func(r): return Color(1.0, 0.42, 0.32) if int(_t("peoples").at_war[r]) > 0 else UiTheme.TEXT},
				{"title": "Hungry", "width": 80, "right": true, "tip": "Their people in hungry places",
					"text": func(r): return _pct(_t("peoples").hungry[r]), "key": func(r): return float(_t("peoples").hungry[r]),
					"colour": func(r): return Part2Hud.HUNGER if float(_t("peoples").hungry[r]) > 0.05 else UiTheme.TEXT},
				{"title": "Knows", "width": 70, "right": true, "tip": "Capabilities they use", "text": func(r): return str(_t("peoples").capabilities[r]),
					"key": func(r): return float(_t("peoples").capabilities[r])},
				{"title": "Newest", "width": 190, "tip": "The capability they took up most recently, and the year",
					"text": func(r): return "—" if int(_t("peoples").newest[r]) < 0 else "%s, %d" % [_word(shorts, _t("peoples").newest[r]), Game.part2_year(float(_t("peoples").newest_years[r]))],
					"key": func(r): return float(_t("peoples").newest_years[r])},
				{"title": "Largest place", "width": 170, "text": func(r): return String(_t("peoples").largest_name[r]), "key": func(r): return String(_t("peoples").largest_name[r])},
			], true, 1)
		1:
			_table.name_of = func(r): return String(_t("places").name[r]) + " " + String(_t("places").people_name[r])
			_table.is_followed = func(r): return main.follows(1, int(_t("places").id[r]))
			_table.set_columns([
				{"title": "Place", "width": 180, "text": func(r): return String(_t("places").name[r]), "key": func(r): return String(_t("places").name[r]),
					"swatch": func(r): return Palette.PEOPLE[posmod(int(_t("places").people[r]), Palette.PEOPLE.size())]},
				{"title": "People", "width": 150, "text": func(r): return Part2Hud.chip_name({"name": _t("places").people_name[r]}), "key": func(r): return String(_t("places").people_name[r])},
				{"title": "Rank", "width": 120, "text": func(r): return _rank_word(r), "key": func(r): return float(_t("places").rank[r]) - (10.0 if _t("places").mobile[r] else 0.0)},
				_num_col("Population", 100, "places", "population", "The people who live there"),
				_growth_col("places"),
				{"title": "Food ahead", "width": 110, "right": true, "tip": "Food for the year ahead, in months: their stores and the harvest they expect",
					"text": func(r): return Part2Hud.months(float(_t("places").food_year[r])), "key": func(r): return float(_t("places").food_year[r]),
					"colour": func(r): return Part2Hud.HUNGER if float(_t("places").food_year[r]) < 0.5 else UiTheme.TEXT},
				{"title": "Hunger", "width": 80, "right": true, "tip": "The share of last season's need that went unmet",
					"text": func(r): return _pct(_t("places").hunger[r]) if float(_t("places").hunger[r]) > 0.005 else "—", "key": func(r): return float(_t("places").hunger[r]),
					"colour": func(r): return Part2Hud.HUNGER if float(_t("places").hunger[r]) > 0.05 else UiTheme.TEXT},
				{"title": "Trouble", "width": 100, "tip": "Warned or in crisis (drought, flood, cold, crowding), at war, or raided in the last ten years",
					"text": func(r): return TROUBLE[clampi(int(_t("places").trouble[r]), 0, 4)], "key": func(r): return float(_t("places").trouble[r]),
					"colour": func(r): return TROUBLE_COLOURS[clampi(int(_t("places").trouble[r]), 0, 4)]},
				{"title": "Knows", "width": 70, "right": true, "tip": "Capabilities in use", "text": func(r): return str(_t("places").capabilities[r]),
					"key": func(r): return float(_t("places").capabilities[r])},
				{"title": "Trade", "width": 90, "right": true, "tip": "Goods in and out a year (its market's memory)",
					"text": func(r): return Part2Hud.short_number(float(_t("places").trade[r])), "key": func(r): return float(_t("places").trade[r])},
			], true, 3)
		2:
			_table.name_of = func(r): return String(_t("routes").from_name[r]) + " " + String(_t("routes").to_name[r])
			_table.set_columns([
				{"title": "From", "width": 180, "text": func(r): return String(_t("routes").from_name[r]), "key": func(r): return String(_t("routes").from_name[r])},
				{"title": "To", "width": 180, "text": func(r): return String(_t("routes").to_name[r]), "key": func(r): return String(_t("routes").to_name[r])},
				_num_col("Carried a year", 120, "routes", "carried", "Goods that arrived along it last year, all kinds"),
				{"title": "Most carried", "width": 130, "text": func(r): return _word(goods, _t("routes").main_good[r]), "key": func(r): return _word(goods, _t("routes").main_good[r])},
				{"title": "Goods", "width": 260, "tip": "Every good carried between them", "text": func(r): return _goods_words(goods, int(_t("routes").goods[r])),
					"key": func(r): return float(_bits(int(_t("routes").goods[r])))},
				{"title": "Days", "width": 70, "right": true, "tip": "Days on the way", "text": func(r): return "%d" % roundi(float(_t("routes").days[r])), "key": func(r): return float(_t("routes").days[r])},
				{"title": "By", "width": 70, "text": func(r): return "sea" if _t("routes").sea[r] else "land", "key": func(r): return float(_t("routes").sea[r])},
				{"title": "Routes", "width": 70, "right": true, "tip": "Separate cargoes between the two", "text": func(r): return str(_t("routes").routes[r]), "key": func(r): return float(_t("routes").routes[r])},
			], false, 2)
		3:
			_table.name_of = func(r): return String(_t("knowledge").name[r]) + " " + String(_t("knowledge").get("latest_place", PackedStringArray())[r] if r < _t("knowledge").get("latest_place", PackedStringArray()).size() else "")
			_table.set_columns([
				{"title": "Capability", "width": 230, "expand": true, "text": func(r): return Part2Hud.chip_name({"name": _t("knowledge").name[r]}), "key": func(r): return String(_t("knowledge").name[r])},
				{"title": "First", "width": 240, "expand": true, "tip": "The first place to use it: place, year and people",
					"text": func(r): return _where_when_who(_place_of("first_place", r), float(_t("knowledge").first_years[r]), String(_t("knowledge").first_people[r])), "key": func(r): return _when(float(_t("knowledge").first_years[r]))},
				{"title": "Places ever", "width": 105, "right": true, "tip": "Distinct places that have ever used this capability", "text": func(r): return Part2Hud.num(_t("knowledge").places[r]), "key": func(r): return float(_t("knowledge").places[r])},
				{"title": "Using now", "width": 105, "right": true, "tip": "Living settlements using this capability now", "text": func(r): return Part2Hud.num(_t("knowledge").using_now[r]), "key": func(r): return float(_t("knowledge").using_now[r])},
				{"title": "Peoples", "width": 85, "right": true, "tip": "Peoples using it now", "text": func(r): return str(_t("knowledge").peoples[r]), "key": func(r): return float(_t("knowledge").peoples[r])},
				{"title": "Latest place", "width": 240, "expand": true, "tip": "The last place to take it up: place, year and people",
					"text": func(r): return _where_when_who(_place_of("latest_place", r), float(_t("knowledge").latest_years[r]), String(_t("knowledge").latest_people[r])), "key": func(r): return _when(float(_t("knowledge").latest_years[r]))},
				{"title": "Latest people", "width": 210, "expand": true, "tip": "The last people to take it up as their own",
					"text": func(r): return _when_who(float(_t("knowledge").latest_people_years[r]), String(_t("knowledge").latest_people_new[r])), "key": func(r): return _when(float(_t("knowledge").latest_people_years[r]))},
			], false, 5)
		4:
			_table.name_of = func(r): return "%s %s %s %s %s" % [String(_record[r].get("title", "")), String(_record[r].get("text", "")),
				String(_record[r].get("cause", "")), String(_record[r].get("next", "")), String(KIND_WORDS.get(int(_record[r].kind), ""))]
			_table.detail_of = func(r):
				if r < 0 or r >= _record.size():
					return {}
				var e: Dictionary = _record[r]
				return {
					"title": String(e.get("title", "")),
					"text": String(e.get("text", "")),
					"cause": String(e.get("cause", "")),
					"next": String(e.get("next", "")),
					"can_visit": bool(e.get("has_place", false)),
				}
			_table.set_columns([
				{"title": Game.part2_year_word().capitalize(), "width": 85, "right": true, "text": func(r): return str(Game.part2_year(float(_record[r].years))), "key": func(r): return float(_record[r].years)},
				{"title": "Kind", "width": 115, "text": func(r): return String(KIND_WORDS.get(int(_record[r].kind), "")), "key": func(r): return String(KIND_WORDS.get(int(_record[r].kind), ""))},
				{"title": "What", "width": 280, "expand": true, "text": func(r): return String(_record[r].title), "key": func(r): return String(_record[r].title)},
				{"title": "What happened", "width": 620, "expand": true, "text": func(r): return String(_record[r].text), "key": func(r): return String(_record[r].text)},
			], false, 0, true)
		5:
			_table.name_of = func(r): return String(_census.name[r])
			_table.set_columns([
				{"title": "District", "width": 310, "text": func(r): return String(_census.name[r]), "key": func(r): return String(_census.name[r])},
				{"title": "People at count", "width": 150, "right": true, "text": func(r): return Part2Hud.num(_census.population[r]), "key": func(r): return float(_census.population[r])},
				{"title": "Food reserves", "width": 150, "right": true, "text": func(r): return Part2Hud.months(float(_census.reserves[r])), "key": func(r): return float(_census.reserves[r])},
			], false, 1)
		6:
			_table.name_of = func(r): return _atlas_place(_atlas.changes[r])
			_table.set_columns([
				{"title": "District", "width": 310, "text": func(r): return _atlas_place(_atlas.changes[r]), "key": func(r): return _atlas_place(_atlas.changes[r])},
				{"title": "First survey", "width": 330, "text": func(r): return _atlas_features(_atlas.changes[r].before), "key": func(r): return int(_atlas.changes[r].before)},
				{"title": "Today", "width": 330, "text": func(r): return _atlas_features(_atlas.changes[r].after), "key": func(r): return int(_atlas.changes[r].after)},
			], false, 0)


static func _atlas_place(row: Dictionary) -> String:
	if not row.before_name.is_empty() and not row.after_name.is_empty() and row.before_name != row.after_name:
		return "%s → %s" % [row.before_name, row.after_name]
	if not row.after_name.is_empty():
		return row.after_name
	return row.before_name if not row.before_name.is_empty() else "District %d" % row.cell


static func _atlas_features(bits: int) -> String:
	var names := PackedStringArray()
	for i in 4:
		if bits & (1 << i):
			names.append(["Settlement", "Road", "Coast", "Ruin"][i])
	return ", ".join(names) if not names.is_empty() else "—"


func _num_col(title: String, width: int, table: String, field: String, tip: String) -> Dictionary:
	return {"title": title, "width": width, "right": true, "tip": tip,
		"text": func(r): return Part2Hud.num(_t(table)[field][r]), "key": func(r): return float(_t(table)[field][r])}


func _growth_col(table: String) -> Dictionary:
	return {"title": "Growth", "width": 90, "right": true,
		"tip": "Change in people over the last %d %ss (— until the ledger has watched that long)" % [int(SocietyLegend.rules().get("past_years", 10)), Game.part2_year_word()],
		"text": func(r): return _growth_text(_t(table), r), "key": func(r): return float(_t(table).growth[r]) if float(_t(table).growth_years[r]) > 0.0 else -1e9,
		"colour": func(r): return _growth_colour(_t(table), r)}


static func _growth_text(t: Dictionary, r: int) -> String:
	if float(t.growth_years[r]) <= 0.0:
		return "—"
	var g := float(t.growth[r])
	return "%+.0f%%" % (g * 100.0) if absf(g) >= 0.005 else "0%"


static func _growth_colour(t: Dictionary, r: int) -> Color:
	if float(t.growth_years[r]) <= 0.0:
		return UiTheme.MUTED
	var g := float(t.growth[r])
	return Color(0.55, 0.85, 0.55) if g > 0.02 else (Part2Hud.HUNGER if g < -0.02 else UiTheme.TEXT)


func _rank_word(r: int) -> String:
	return rank_word(_t("places"), r)


# A people's places in words, largest kinds first: "113 towns, 2,048 villages".
static func _places_text(t: Dictionary, r: int) -> String:
	var parts := []
	for pair in [["cities", "city", "cities"], ["towns", "town", "towns"], ["villages", "village", "villages"], ["camps", "camp", "camps"]]:
		var n := int(t[pair[0]][r])
		if n > 0:
			parts.append("%s %s" % [Part2Hud.num(n), pair[1] if n == 1 else pair[2]])
	return ", ".join(parts) if not parts.is_empty() else "—"


static func rank_word(places: Dictionary, r: int) -> String:
	if places.mobile[r]:
		return "Herders' camp" if int(places.way[r]) == 2 else "Band"
	return MapSymbols.RANK_WORDS[clampi(int(places.rank[r]), 0, 5)]


static func _word(words: PackedStringArray, i) -> String:
	var k := int(i)
	return words[k] if k >= 0 and k < words.size() else ""


static func _pct(v) -> String:
	return "%d%%" % roundi(float(v) * 100.0)


static func _bits(v: int) -> int:
	var n := 0
	while v != 0:
		n += v & 1
		v >>= 1
	return n


static func _goods_words(goods: PackedStringArray, bits: int) -> String:
	var out := PackedStringArray()
	for k in goods.size():
		if bits & (1 << k):
			out.append(goods[k])
	return ", ".join(out)


static func _when(years: float) -> float:
	return years if years >= 0.0 else 1e12  # never: last when earliest first


func _place_of(field: String, r: int) -> String:
	var arr: PackedStringArray = _t("knowledge").get(field, PackedStringArray())
	return String(arr[r]) if r >= 0 and r < arr.size() else ""


static func _when_who(years: float, who: String) -> String:
	if years < 0.0:
		return "—"
	return "%d, %s" % [Game.part2_year(years), Part2Hud.chip_name({"name": who})]


static func _where_when_who(place: String, years: float, who: String) -> String:
	if years < 0.0:
		return "—"
	var p := Game.sentence(place.strip_edges())
	var who_s := Part2Hud.chip_name({"name": who})
	return "%s (%d, %s)" % [p, Game.part2_year(years), who_s] if p != "" else "%d, %s" % [Game.part2_year(years), who_s]


func _summary_text() -> String:
	var peoples := _t("peoples")
	var places := _t("places")
	match tab:
		0:
			var total := 0.0
			for v in peoples.get("population", PackedFloat64Array()):
				total += v
			return "%s · %s people. Sorted by %s." % [Part2Hud.count(peoples.get("count", 0), "people", "peoples"), Part2Hud.num(total), _sorted_by()]
		1:
			var n := int(places.get("count", 0))
			if n == 0:
				return ""
			var biggest := 0
			var hungriest := -1
			var towns := 0
			for r in n:
				if float(places.population[r]) > float(places.population[biggest]):
					biggest = r
				if float(places.hunger[r]) > 0.05 and (hungriest < 0 or float(places.food_year[r]) < float(places.food_year[hungriest])):
					hungriest = r
				if int(places.rank[r]) >= 3 and not places.mobile[r]:
					towns += 1
			var s := "%s, %d of them towns or cities. Largest: %s (%s people)." % [Part2Hud.count(n, "place"), towns, places.name[biggest], Part2Hud.num(places.population[biggest])]
			if hungriest >= 0:
				s += " Hungriest: %s, %s ahead." % [places.name[hungriest], Part2Hud.months(float(places.food_year[hungriest]))]
			return s
		2:
			var routes := _t("routes")
			if int(routes.get("count", 0)) == 0:
				return "No goods are carried between places yet."
			if main.state.get("society", {}).get("trade_lens", false):
				return "Choose a row to visit the route, then inspect it to read the last cargo."
			return "The %d busiest ways between places. Busiest: %s to %s, %s goods a year." % [int(routes.count),
				routes.from_name[0], routes.to_name[0], Part2Hud.num(routes.carried[0])]
		3:
			var k := _t("knowledge")
			var latest := -1
			for r in int(k.get("count", 0)):
				if float(k.latest_people_years[r]) >= 0.0 and (latest < 0 or float(k.latest_people_years[r]) > float(k.latest_people_years[latest])):
					latest = r
			# Chronicles keeps what nobody has come to yet out of the book.
			var more := " Others are written here when some place first uses them." if k.get("unseen", false) else ""
			if latest < 0:
				return "No people has taken up a capability yet." + more
			return "Most recently, %s took up %s (%s %d). Click a row to see where it spread." % [Part2Hud.chip_name({"name": k.latest_people_new[latest]}),
				String(k.name[latest]), Game.part2_year_word(), Game.part2_year(float(k.latest_people_years[latest]))] + more
		4:
			if _record.is_empty():
				return "No entries in the record yet."
			var oldest := Game.part2_year(float(_record[-1].years))
			if _record.size() >= 240:
				return "%s in the record, newest first (holds up to 240: your acts and key milestones stay, while older routine events roll off; oldest shown: year %d)." % [
					Part2Hud.count(_record.size(), "entry", "entries"), oldest]
			return "%s in the record, newest first (holds up to 240 entries; oldest shown: year %d)." % [
				Part2Hud.count(_record.size(), "entry", "entries"), oldest]
		5:
			if _census.get("season", -1) < 0:
				return _needs("a Census roll", CENSUS_ROLL)
			var since := int(main.state.society.season) - int(_census.season)
			return "%s counted %s ago. Renewed at each harvest." % [Part2Hud.count(_census.count, "district"), ShellPage.seasons(since)]
		6:
			if _atlas.get("season", -1) < 0:
				return "The first survey begins next season."
			return "%s since the survey, %s ago." % [
				Part2Hud.count(_rows(), "changed district"), ShellPage.seasons(int(main.state.society.season) - int(_atlas.season))]
	return ""


func _sorted_by() -> String:
	var c := _table.sort_column
	return String(_table.columns[c].title).to_lower() if c >= 0 and c < _table.columns.size() else "nothing"


# --- Rows that lead somewhere -------------------------------------------------------------------

func _go(r: int) -> void:
	var travel: Travel = main.travel
	match tab:
		0:
			toggle()
			travel.to_land(_t("peoples").direction[r], String(_t("peoples").name[r]), 700.0)
		1:
			toggle()
			travel.to(_t("places").direction[r])
		2:
			var a: Vector3 = _t("routes").from_direction[r]
			var b: Vector3 = _t("routes").to_direction[r]
			if a != Vector3.ZERO and b != Vector3.ZERO:
				toggle()
				travel.over(a.slerp(b, 0.5).normalized(), clampf(a.angle_to(b) * 1.6, 0.006, 0.2))
		3:
			# The knowledge layer, on this capability, at the last place to take it up.
			main.knowledge_shown = int(_t("knowledge").practice[r])
			main.set_overlay(Globe.KNOWLEDGE)
			var at: Vector3 = _t("knowledge").latest_direction[r]
			if at != Vector3.ZERO:
				toggle()
				travel.over(at, 0.25)
		4:
			if _record[r].get("has_place", false):
				toggle()
				travel.to_record(_record[r])
		5:
			toggle()
			travel.to(_census.direction[r])
		6:
			toggle()
			travel.to_land(_atlas.changes[r].direction)


func _toggle_follow(r: int) -> void:
	var kind := 0 if tab == 0 else 1
	var id := int(_t("peoples" if tab == 0 else "places").id[r])
	main.follow(kind, id, not main.follows(kind, id))
	_table.queue_redraw()
