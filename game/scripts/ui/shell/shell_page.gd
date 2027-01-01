# Whole-game UI: one page of the workspace. A page is built from what it is
# about (`args`: ids, a direction, a plan) and the latest snapshot, never from
# another page, so Back can build it again. The shell builds it again when
# `key()` changes; `opened` keeps what the player unfolded across that.
class_name ShellPage
extends VBoxContainer

var shell: Control     # GameShell
var main: Node
var args := {}
var opened := {}
var into: Control      # where section() puts what it makes (null: the page itself)
var hosts := false     # it shows a tool that keeps itself current, and gives it back on leaving


func setup(owner_shell: Control, page_args: Dictionary) -> void:
	shell = owner_shell
	main = shell.main
	args = page_args
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	add_theme_constant_override("separation", 16)


# --- What a page answers ----------------------------------------------------------------------

func build() -> void:
	pass


# The page's subject, in a word or two: its heading, and the word on a Back button that leads to it.
func title() -> String:
	return ""


func subtitle() -> String:
	return ""


func preferred_width() -> float:
	return GameShell.WIDTH


# The buttons at the foot, always in view: the next thing to do last.
func footer() -> Array[Control]:
	return []


# Ways to look at the same subject, under its title.
func tabs() -> Array[Control]:
	return []


# What the page is doing: while this stays the same and it has buttons at its foot, they stay where they are.
func stage() -> Variant:
	return null


# Built again when this changes.
func key() -> Array:
	return [society().get("season", 0)]


# Places to ring on the map: [{group} or {direction}, name].
func marks() -> Array:
	return []


# A way to keep lit on the map.
func lit_path() -> PackedVector3Array:
	return PackedVector3Array()


func leave() -> void:
	pass


# With every snapshot: numbers that run on in place, without building the page again.
func live() -> void:
	pass


# Optional partial rebuild when key() changes: return true if updated in place without tearing down the whole page.
func update_in_place() -> bool:
	return false


# --- Reading the world ------------------------------------------------------------------------

func society() -> Dictionary:
	return main.state.get("society", {})


# --- Parts ------------------------------------------------------------------------------------

func section(heading: String) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 8)
	if heading != "":
		box.add_child(ShellTheme.label(heading, ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font()))
	(into if into != null else self).add_child(box)
	return box


static func para(text: String, colour := ShellTheme.TEXT) -> Label:
	return ShellTheme.label(text, ShellTheme.BODY, colour)


static func small(text: String, colour := ShellTheme.MUTED) -> Label:
	return ShellTheme.label(text, ShellTheme.SMALL, colour)


# Someone's own words, and who they are.
static func voice(text: String, who: String) -> Control:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 2)
	var words := ShellTheme.label("“%s”" % text, ShellTheme.VOICE, ShellTheme.SPOKEN, ShellTheme.spoken())
	words.add_theme_constant_override("line_spacing", -3)
	box.add_child(words)
	if who != "":
		box.add_child(small(who))
	return box


# A fact on one line: what it is, and how much.
static func fact(what: String, value: String, colour := ShellTheme.TEXT) -> HBoxContainer:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(ShellTheme.label(what, ShellTheme.BODY, ShellTheme.TEXT))
	row.add_child(ShellTheme.label(value, ShellTheme.BODY, colour, ShellTheme.medium(), false))
	return row


# What an act would be judged by, said before it is paid for: the goal with its numbers, and what may stand
# in its way (sim/play.h, goal_of). Null where the act is not judged.
static func goal(text: String, caveat: String, earns := false) -> VBoxContainer:
	if text == "" and caveat == "":
		return null
	var box := VBoxContainer.new()
	box.name = "Goal"
	box.add_theme_constant_override("separation", 5)
	if text != "":
		box.add_child(ShellTheme.label("What the game will look for", ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.bold()))
		box.add_child(para(text))
	if caveat != "":
		box.add_child(small(caveat, ShellTheme.ACUMEN))
	if text != "" and earns:
		box.add_child(small("Meeting the goal earns 1 Acumen and lets 30 years pass, once, when you choose."))
	return box


# How a followed act came out (Watch::state): its words, "Helped, but fell short of its goal", and its colour.
static func verdict(w: Dictionary) -> String:
	return sentence(String(w["verdict"])).trim_suffix(" of its goal")


static func verdict_colour(w: Dictionary) -> Color:
	return {0: ShellTheme.TEXT, 1: ShellTheme.GAIN, 2: ShellTheme.MUTED, 3: ShellTheme.ACUMEN}.get(int(w["state"]), ShellTheme.LOSS)


# How full something is: a thin bar under its fact.
static func meter(share: float, colour: Color) -> ProgressBar:
	var bar := ProgressBar.new()
	bar.show_percentage = false
	bar.max_value = 1.0
	bar.step = 0.001
	bar.value = clampf(share, 0.0, 1.0)
	bar.custom_minimum_size = Vector2(0, 5)
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.add_theme_stylebox_override("fill", UiTheme._box(colour, Color(0, 0, 0, 0), 3, 0))
	return bar


# A section heading with an optional quiet right-aligned note (e.g., current balance).
func section_headed(heading: String, right_note := "", right_colour := ShellTheme.MUTED) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 7)
	if heading != "":
		var head := HBoxContainer.new()
		head.add_theme_constant_override("separation", 8)
		var title_lbl := ShellTheme.label(heading, ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font())
		head.add_child(title_lbl)
		if right_note != "":
			var rn := ShellTheme.label(right_note, ShellTheme.SMALL, right_colour, ShellTheme.medium(), false)
			rn.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			head.add_child(rn)
		box.add_child(head)
	(into if into != null else self).add_child(box)
	return box


# Compact horizontal metric bar: [[label, value, colour], ...] in one quiet gilded well.
static func metric_strip(items: Array) -> PanelContainer:
	var plate := PanelContainer.new()
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 10, Color(ShellTheme.ACCENT, 0.20)))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 14)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_child(row)
	for i in items.size():
		if i > 0:
			var sep := ColorRect.new()
			sep.color = Color(ShellTheme.ACCENT, 0.18)
			sep.custom_minimum_size = Vector2(1, 0)
			sep.mouse_filter = Control.MOUSE_FILTER_IGNORE
			row.add_child(sep)
		var item: Array = items[i]
		var col := VBoxContainer.new()
		col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		col.add_theme_constant_override("separation", 1)
		col.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var k := ShellTheme.label(String(item[0]), ShellTheme.MIN_FONT, ShellTheme.MUTED, null, false)
		k.clip_text = true
		k.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		col.add_child(k)
		var colour: Color = item[2] if item.size() > 2 else ShellTheme.TEXT
		var v := ShellTheme.label(String(item[1]), ShellTheme.BODY, colour, ShellTheme.bold())
		col.add_child(v)
		row.add_child(col)
	return plate


# Tinted status or receipt banner: icon, bold title, optional concise body, full soft border.
static func status_banner(icon_kind: String, heading: String, body := "", tint := ShellTheme.ACCENT) -> PanelContainer:
	var plate := PanelContainer.new()
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_theme_stylebox_override("panel", ShellTheme._row(Color(tint, 0.10), 11, Color(tint, 0.40)))
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 4)
	col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_child(col)
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	head.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if icon_kind != "":
		var sign := UiIcons.view(icon_kind, 18, tint)
		sign.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		head.add_child(sign)
	head.add_child(ShellTheme.label(heading, ShellTheme.BODY, tint, ShellTheme.bold()))
	col.add_child(head)
	if body != "":
		col.add_child(small(body, ShellTheme.TEXT))
	return plate


# A row to press: a line, what it means under it, and a price or an amount at its end.
static func choice(line: String, meaning: String, end: String, callback: Callable, end_colour := ShellTheme.MUTED, kind := "RowButton") -> Button:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var words := VBoxContainer.new()
	words.add_theme_constant_override("separation", 1)
	words.mouse_filter = Control.MOUSE_FILTER_IGNORE
	words.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	words.add_child(ShellTheme.label(line, ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.medium()))
	if meaning != "":
		words.add_child(small(meaning))
	row.add_child(words)
	if end != "":
		var e := ShellTheme.label(end, ShellTheme.BODY, end_colour, ShellTheme.medium(), false)
		e.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(e)
	return ShellTheme.row_button(row, callback, "%s. %s %s" % [line, meaning, end], kind)


static func link_row(line: String, meaning: String, end: String, callback: Callable, end_colour := ShellTheme.MUTED) -> Button:
	return choice(line, meaning, end, callback, end_colour, "ListRow")


static func focus_choice(line: String, meaning: String, end: String, callback: Callable, end_colour := ShellTheme.ACCENT) -> Button:
	return choice(line, meaning, end, callback, end_colour, "FocusRow")


# More, for whoever wants it: a line that unfolds `fill` below it.
func more(id: String, words: String, fill: Callable) -> Control:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 8)
	var inner := VBoxContainer.new()
	inner.add_theme_constant_override("separation", 8)
	var b := ShellTheme.button("", func(): pass, "QuietButton")
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	var show_it := func():
		var on: bool = opened.get(id, false)
		b.text = ("Hide " if on else "Show ") + words
		inner.visible = on
		if on and inner.get_child_count() == 0:
			fill.call(inner)
	b.pressed.connect(func():
		opened[id] = not opened.get(id, false)
		show_it.call()
		shell.refit())   # the player asked for more room
	box.add_child(b)
	box.add_child(inner)
	show_it.call()
	return box


# A part of the page kept folded until it is asked for: `make` builds it with section(), as it would the page.
func folded(id: String, words: String, make: Callable) -> void:
	add_child(more(id, words, func(inner: Control):
		into = inner
		make.call()
		into = null))


# A change to the land as it was made: what changed, and what was paid. From the world's own record, so it
# reads the same when the page is opened again or the game is loaded.
static func receipt(w: Dictionary) -> String:
	if String(w.get("change", "")) == "":
		return ""
	var paid := float(w.get("paid", 0.0))
	return String(w["change"]) + "." + (" You paid %s Mana." % Part2Hud.mana_price(paid) if paid > 0.0 else "")


static func seasons(n: int) -> String:
	return "%d %s" % [n, "season" if n == 1 else "seasons"]


static func sentence(text: String) -> String:
	return Game.sentence(text)


# "Enrich the soil of the river valley of Bari" -> "Enrich the soil": the page already says where.
static func deed(plan_name: String, place: String) -> String:
	var at := plan_name.find(place) if place != "" else -1
	if at < 0:
		return plan_name
	var words := plan_name.substr(0, at).strip_edges().split(" ")
	while words.size() > 1 and words[-1] in ["of", "at", "under", "to", "from", "in", "the", "into", "over", "through"]:
		words.remove_at(words.size() - 1)
	return " ".join(words)


# A followed act and where it landed, naming the place once: "The river moved, at Pailei".
static func act_at(w: Dictionary, district: String, quote := false) -> String:
	var at := String(w["place"])
	var did := deed(deed(String(w["what"]), district), at)
	return ("“%s” at %s" if quote else "%s, at %s") % [did, at]
