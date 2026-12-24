# A Ledger for a Growing World: the legend of each society view (Globe.SOCIETY_VIEWS),
# built from the same palette entries the shader reads (Palette.SOCIETY) and the
# core's names (SimCore.ledger_rules), so the key always matches the map.
class_name SocietyLegend
extends RefCounted

const ICONS := ["density", "borders", "village", "trade", "hunger", "capability", "belief", "speech", "war", "sprout"]
const TIPS := [
	"Population: where people live, from a few on the edge of a people's land to the crowded heart of a city",
	"Peoples: whose land it is; striped where two peoples share it",
	"Settlements: every village, town and city by its rank, its colour spreading over the land it draws on",
	"Trade: the goods carried along each way in a year, coloured by what is carried most",
	"Food: months of food each place has for the year ahead; hatched where people are hungry now",
	"Capabilities: how many of the fourteen capabilities each place uses (the Knowledge layer shows where one spread)",
	"Beliefs: each people's strongest belief, brighter the more firmly held",
	"Speech: peoples who still understand each other share a colour; dark lines where speech parts",
	"Conflict: land fought over in war, places raided lately and ways where raiders threaten",
	"Crops and herds: where each wild ancestor grows (hatched), and the crop and herd each place lives by",
]

static var _rules := {}


static func rules() -> Dictionary:
	if _rules.is_empty():
		_rules = SimCore.ledger_rules()
	return _rules


static func build(box: VBoxContainer, view: int, main: Node) -> void:
	var state: Dictionary = main.state
	match view:
		0:
			# Log people per cell: R = log1p(people) / log1p(50,000); shown per km².
			var area := _cell_km2(state)
			var stops := [0.0, 0.25, 0.5, 0.75, 1.0]
			var labels := []
			for t in stops:
				labels.append(Part2Hud.short_number(maxf(exp(t * log(50001.0)) - 1.0 / area, 0.0)))
			_ramp(box, Palette.SOCIETY.population.ramp, labels, "people per km²")
			_note(box, "Grey: land a people uses with no one living on it")
		1:
			var items := []
			for p in state.get("society", {}).get("peoples", []):
				items.append([Part2Hud.chip_name(p), Palette.PEOPLE[posmod(int(p.id), Palette.PEOPLE.size())]])
			_swatches(box, items.slice(0, 12))
			if items.size() > 12:
				_note(box, "and %d more peoples" % (items.size() - 12))
			_note(box, "Striped: land two peoples share. Darker at the edge of a people's land.")
		2:
			var items := []
			var kinds: Array = Palette.SOCIETY.settlements.kinds
			for i in MapSymbols.RANK_WORDS.size():
				items.append([MapSymbols.RANK_WORDS[i], kinds[i]])
			_swatches(box, items)
			_note(box, "Strongest on the place; a town reaches two rings of land, a city three, a great city four")
		3:
			var items := []
			var kinds: Array = Palette.SOCIETY.trade.kinds
			for i in Palette.GOOD_KINDS.size():
				items.append([Palette.GOOD_KINDS[i], kinds[i]])
			_swatches(box, items)
			var full := float(rules().get("trade_full", 2000.0))
			_ramp(box, Palette.SOCIETY.trade.ramp, ["1", Part2Hud.short_number(exp(0.5 * log(full + 1.0)) - 1.0), Part2Hud.short_number(full) + "+"],
				"goods a year along the way (by sea: bluer)")
			_lines(box)
		4:
			_ramp(box, Palette.SOCIETY.food.ramp, ["none", "6", "12", "18", "24+"], "months of food ahead")
			_note(box, "Hatched red: hungry now")
		5:
			var n: int = rules().get("practices", []).size()
			_ramp(box, Palette.SOCIETY.capabilities.ramp, ["0", str(roundi(n * 0.0625)), str(roundi(n * 0.25)), str(roundi(n * 0.5625)), str(n)],
				"capabilities in use")
			_note(box, "Where one capability spread, and when: the Knowledge layer")
		6:
			var items := []
			var names: PackedStringArray = rules().get("beliefs", PackedStringArray())
			var kinds: Array = Palette.SOCIETY.beliefs.kinds
			for i in names.size():
				items.append([names[i], kinds[i]])
			_swatches(box, items, 1)
			_note(box, "Grey: no belief held firmly yet")
		7:
			_note(box, "One colour for each family of speech: the colour of its oldest people. Peoples apart for about 800 years no longer understand each other.")
		8:
			var kinds: Array = Palette.SOCIETY.conflict.kinds
			_swatches(box, [["war: land fought over", kinds[0]], ["raided (fades over %d years)" % int(Game.part2_years(float(rules().get("raid_years", 60.0)))), kinds[1]],
				["raiders threaten this way", kinds[2]]], 1)
		9:
			var items := []
			var names: Array = SimCore.society_rules().get("living_kinds", [])
			var kinds: Array = Palette.SOCIETY.crops.kinds
			for i in mini(names.size(), kinds.size()):
				items.append([String(names[i].name), kinds[i]])
			_swatches(box, items, 2)
			_note(box, "Solid: the crop a place lives by; striped over it: its herd. Hatched: where the kind grows wild, anywhere on the planet.")


# The area of one cell of the society's grid, km².
static func _cell_km2(state: Dictionary) -> float:
	var cells := float(state.get("cell_count", 1))
	var area := float(state.get("physics", {}).get("surface_area_km2", 5.1e8))
	return maxf(area / maxf(cells, 1.0), 1.0)


static func _note(box: VBoxContainer, text: String) -> void:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size.x = 300
	l.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 3)
	l.add_theme_color_override("font_color", UiTheme.MUTED)
	box.add_child(l)


# How the lines between places are drawn (trade_line.gdshader, trade_route.gdshader).
static func _lines(box: VBoxContainer) -> void:
	for k in [[0, "%s: %s" % [TradeView.STATUS[0], TradeView.STATUS_WORDS[0]]], [1, "%s: %s" % [TradeView.STATUS[1], TradeView.STATUS_WORDS[1]]],
			[2, "%s: %s" % [TradeView.STATUS[2], TradeView.STATUS_WORDS[2]]], [3, "Contact only: the peoples have met, and trade nothing"]]:
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 8)
		row.add_child(LineKey.new(int(k[0])))
		var l := Label.new()
		l.text = k[1]
		l.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 3)
		row.add_child(l)
		box.add_child(row)


# A line's style, drawn as on the map.
class LineKey extends Control:
	var style := 0

	func _init(which: int) -> void:
		style = which
		custom_minimum_size = Vector2(44, 14)
		size_flags_vertical = Control.SIZE_SHRINK_CENTER
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var y := size.y * 0.5
		var good: Color = TradeView.GOOD_COLOURS[0]
		match style:
			0: draw_line(Vector2(0, y), Vector2(size.x, y), good, 3.0, true)
			1: draw_line(Vector2(0, y), Vector2(size.x, y), Color(good, 0.55), 1.5, true)
			2:
				for x in [0.0, 17.0, 34.0]:
					draw_line(Vector2(x, y), Vector2(x + 9.0, y), TradeView.CLOSED, 3.0)
			_:
				for i in 8:
					draw_circle(Vector2(2.0 + i * 5.7, y), 1.5, Color(0.92, 0.86, 0.70))


static func _swatches(box: VBoxContainer, items: Array, per_row := 2) -> void:
	var grid := GridContainer.new()
	grid.columns = per_row * 2
	grid.add_theme_constant_override("h_separation", 6)
	grid.add_theme_constant_override("v_separation", 2)
	for it in items:
		var sw := ColorRect.new()
		sw.color = it[1]
		sw.custom_minimum_size = Vector2(14, 14)
		sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		grid.add_child(sw)
		var l := Label.new()
		l.text = String(it[0])
		l.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 3)
		grid.add_child(l)
	box.add_child(grid)


static func _ramp(box: VBoxContainer, colours: Array, labels: Array, unit: String) -> void:
	var g := Gradient.new()
	var offsets := PackedFloat32Array()
	for i in colours.size():
		offsets.append(float(i) / float(colours.size() - 1))
	g.offsets = offsets
	g.colors = PackedColorArray(colours)
	var tex := GradientTexture1D.new()
	tex.gradient = g
	var rect := TextureRect.new()
	rect.texture = tex
	rect.stretch_mode = TextureRect.STRETCH_SCALE
	rect.custom_minimum_size = Vector2(300, 12)
	box.add_child(rect)
	var row := HBoxContainer.new()
	for i in labels.size():
		var l := Label.new()
		l.text = String(labels[i])
		l.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 3)
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT if i == 0 else (HORIZONTAL_ALIGNMENT_RIGHT if i == labels.size() - 1 else HORIZONTAL_ALIGNMENT_CENTER)
		row.add_child(l)
	box.add_child(row)
	var u := Label.new()
	u.text = unit
	u.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 3)
	u.add_theme_color_override("font_color", UiTheme.MUTED)
	box.add_child(u)
