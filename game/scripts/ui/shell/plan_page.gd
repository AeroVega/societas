# Whole-game UI: one change to the land, before it is made. Structured as a
# scannable 3-zone decision sheet: Before -> After shift, single-line Cost &
# Balance ledger strip, and expected outcome / goal. Preserves all frozen
# preview, quoted price, and refusal guarantees.
#   args: plan (as SimCore.plan_resource gave it), direction, group (-1: open
#   land), place, rings (Sandbox: how much land at once)
extends ShellPage

const STOCK := 5
const SALT := 2
const WAIT_MS := 5000
const Cause := preload("res://scripts/ui/cause_readout.gd")

var _plan := {}
var _sent := -1          # the edits counted when it was sent
var _sent_ms := 0
var _asked := 0          # the core's answers counted then (state.edit_reply)
var _edits := 0          # the edits counted, and the Mana held, when this was planned
var _have := 0.0
var _trouble := ""       # why the last try was not made


func title() -> String:
	return deed(String(args["plan"].get("name", "")), _place())


func subtitle() -> String:
	return "At %s · %s until you confirm" % [_where(), "Nothing changes" if main.free_play() else "Nothing is spent"]


func _place() -> String:
	return String(args.get("place", main.sim.get_group(int(args["group"])).get("place", "")))


func _where() -> String:
	return shell.group_name(int(args["group"])) if int(args["group"]) >= 0 else _place()


# How much of a village's stores one change moves, as the core offered it.
func _amount(p: Dictionary) -> float:
	return absf(float(p.get("amount", 0.0))) if int(p["kind"]) == STOCK else 0.0


func key() -> Array:
	return [society().get("season", 0), society().get("resource_edits", 0), floori(float(society().get("mana", 0.0))), _sent >= 0 and Time.get_ticks_msec() - _sent_ms > WAIT_MS]


# The answer is in the snapshot: say so now, with the balance it changed, not at the page's next turn.
func live() -> void:
	if _sent >= 0 and (int(society().get("resource_edits", 0)) > _sent or _refusal() != ""):
		shell.refresh_page()


# Why the edit that was sent was not made ("": no such answer).
func _refusal() -> String:
	var reply: Dictionary = main.state.get("edit_reply", {})
	return String(reply.get("why", "")) if int(reply.get("serial", 0)) > _asked and not reply.get("made", false) else ""


func marks() -> Array:
	return [{"group": int(args["group"]), "name": _where()}] if int(args["group"]) >= 0 else [{"direction": args["direction"], "name": sentence(_place())}]


func build() -> void:
	if _sent >= 0:
		if int(society().get("resource_edits", 0)) > _sent:
			_made()
			return
		if _refusal() != "":
			_sent = -1
			_trouble = _refusal()
		elif Time.get_ticks_msec() - _sent_ms > WAIT_MS:
			_sent = -1
			_trouble = "No answer came back. If the change was made after all, it stands under Generations, and asking again will not pay twice."
	# Planned again each time, so the price and who it touches stay current; but once it is sent, what the
	# player agreed to stays on view until the answer comes.
	if _sent < 0:
		var p: Dictionary = args["plan"]
		var asked := int(p.get("group", -1)) if int(p["kind"]) == STOCK or int(args["group"]) < 0 else int(args["group"])
		_plan = main.sim.plan_resource(int(p["kind"]), int(p["good"]), bool(p["add"]), args["direction"], int(args.get("rings", 0)), _amount(p), asked)
		_edits = int(society().get("resource_edits", 0))
		_have = float(society().get("mana", 0.0))
	if _trouble != "":
		add_child(status_banner("warning", "Change not applied", _trouble, ShellTheme.LOSS))
	if not _plan.get("valid", false):
		add_child(para(String(_plan.get("reason", "This can't be done here now.")), ShellTheme.LOSS))
		return
	var salt := int(_plan["kind"]) == SALT
	if salt:
		_salt_shift()
	else:
		_shift()
	if not main.free_play():
		_price()
	_expected()
	if not salt:
		_touched()
	_goal()


func _salt_shift() -> void:
	var adding: bool = _plan["add"]
	var access: Array = _plan["salt_access"]
	var changed := access.any(func(a): return a["before"] != a["after"])
	var access_words := "None in reach" if access.is_empty() else "Access changes" if changed else "Same access"
	if access.size() == 1 and changed:
		access_words = "Gains a source" if access[0]["after"] else "Loses its source"
	var box := section("If you apply this")
	box.add_child(Cause.chain([
		["Salt on the land", "Source added" if adding else "Source removed", ShellTheme.GOLD_SOFT],
		["Local access", access_words, ShellTheme.TEXT if changed else ShellTheme.MUTED],
		["Salt in store", "Unchanged now", ShellTheme.TEXT],
	]))
	if access.is_empty():
		box.add_child(small("Inspect land on or beside a community to see who could work the salt."))
	elif changed:
		box.add_child(small("Check Salt supply at the affected places after a season to see what they actually make or get by trade."))
	else:
		box.add_child(small("This leaves nearby communities with the same local access."))
	box.add_child(more("salt_evidence", "salt evidence", func(into: Control):
		into.add_child(small("People work salt in their own district or an adjoining one. Production depends on available hands and what trade already supplies."))
		for a in access:
			var result := "Still no local source"
			if a["after"]:
				result = "Keeps local access" if a["before"] else "Gains a local source"
			elif a["before"]:
				result = "Loses local access"
			into.add_child(choice(sentence(String(a["place"])), result, "", func(): shell.open_place(int(a["group"]), false)))
		for buyer in _plan.get("affected", []):
			into.add_child(choice(sentence(String(buyer["place"])), String(buyer["how"]) + " · supply may change",
				"", func(): shell.open_place(int(buyer["group"]), false)))
		var cells: PackedVector3Array = _plan["cells"]
		if cells.size() > 1:
			into.add_child(small("%d districts change together." % cells.size()))))


# Zone 1: Before -> After shift in a quiet gilded well.
func _shift() -> void:
	var box := section("")
	var plate := PanelContainer.new()
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 11, Color(ShellTheme.ACCENT, 0.22)))
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 6)
	col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_child(col)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	col.add_child(row)
	var now_box := VBoxContainer.new()
	now_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	now_box.add_theme_constant_override("separation", 1)
	now_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	now_box.add_child(ShellTheme.label("Now", ShellTheme.MIN_FONT, ShellTheme.MUTED, null, false))
	now_box.add_child(ShellTheme.label(sentence(String(_plan["before"])), ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.regular()))
	row.add_child(now_box)
	var arrow := ShellTheme.label("→", ShellTheme.SECTION, ShellTheme.ACCENT, ShellTheme.bold(), false)
	arrow.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(arrow)
	var after_box := VBoxContainer.new()
	after_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	after_box.add_theme_constant_override("separation", 1)
	after_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	after_box.add_child(ShellTheme.label("After", ShellTheme.MIN_FONT, ShellTheme.ACCENT, null, false))
	after_box.add_child(ShellTheme.label(sentence(String(_plan["after"])), ShellTheme.BODY, ShellTheme.GOLD_SOFT, ShellTheme.bold()))
	row.add_child(after_box)
	var summary := String(_plan.get("summary", ""))
	if summary != "":
		col.add_child(small(summary))
	var wide: int = (_plan.get("cells", PackedVector3Array()) as PackedVector3Array).size()
	if wide > 1:
		col.add_child(small("%d districts change together." % wide))
	box.add_child(plate)


# It is made: the result, what was paid and what is left, all from the snapshot that has them.
func _made() -> void:
	_sent = -1
	if main.free_play():   # one change after another: back to the land
		main.ui.flash("Done: %s, now %s." % [String(_plan["before"]), String(_plan["after"])])
		shell.back.call_deferred()
		return
	main.set_paused(true, "your change is made; let time run to see what comes of it")
	var record := -1
	for w in society().get("watches", []):
		if String(w.get("change", "")) != "":
			record = maxi(record, int(w["record"]))
	shell.open.call_deferred("generations", {"made": true, "record": record}, "replace")


# Zone 2: Cost and balance in one horizontal ledger strip.
func _price() -> void:
	var cost := float(_plan.get("cost", 0.0))
	var afford: bool = _plan.get("affordable", false)
	var third: Array = ["Left after", "%s Mana" % Part2Hud.mana_held(_have - cost), ShellTheme.TEXT] if afford \
		else ["Still needed", "%s Mana" % Part2Hud.mana_price(ceilf((cost - _have) * 10.0) / 10.0), ShellTheme.LOSS]
	add_child(metric_strip([
		["Cost", "%s Mana" % Part2Hud.mana_price(cost), ShellTheme.MANA if afford else ShellTheme.LOSS],
		["You have", "%s Mana" % Part2Hud.mana_held(_have), ShellTheme.TEXT],
		third,
	]))


# What it is expected to do for their food, and when (SimCore.plan_resource: the simulation's own forecast).
func _expected() -> void:
	if not _plan.get("has_food", false):
		return
	var box := section("Expected food effect")
	var months := (float(_plan["food_after"]) - float(_plan["food_before"])) * 12.0
	var words := "No more food soon" if bool(_plan["add"]) else "Little food lost soon"
	var colour := ShellTheme.MUTED
	if absf(months) >= 0.25:
		words = "%.1f months %s food each, %s" % [absf(months), "more" if months > 0.0 else "less", String(_plan["when"])]
		colour = ShellTheme.GAIN if months > 0.0 else ShellTheme.LOSS
	box.add_child(ShellTheme.label(words, ShellTheme.BODY, colour, ShellTheme.bold()))
	box.add_child(small(String(_plan["forecast"])))


func _touched() -> void:
	var touched: Array = _plan.get("affected", [])
	var box := section("Who it touches")
	if touched.is_empty():
		box.add_child(small("No one lives near enough to feel it."))
		return
	for a in touched:
		var loses: bool = a.get("loses", false)
		var maybe: bool = a.get("maybe", false)
		var word := "Perhaps" if maybe else ("Loses" if loses else "Gains")
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 10)
		var w := ShellTheme.label(word, ShellTheme.SMALL, ShellTheme.MUTED if maybe else (ShellTheme.LOSS if loses else ShellTheme.GAIN), ShellTheme.bold(), false)
		w.custom_minimum_size.x = 64
		w.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		row.add_child(w)
		row.add_child(para("%s: %s" % [sentence(String(a["place"])), String(a["how"])]))
		box.add_child(row)


# What it will be judged by, said before the Mana is spent.
func _goal() -> void:
	var said := goal(String(_plan.get("goal", "")), String(_plan.get("caveat", "")), main.mode_rules().get("earned_jump", false))
	if said != null:
		var plate := PanelContainer.new()
		plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
		plate.add_theme_stylebox_override("panel", ShellTheme._row(Color(ShellTheme.ACCENT, 0.035), 10, Color(ShellTheme.ACCENT, 0.14)))
		plate.add_child(said)
		add_child(plate)


func footer() -> Array[Control]:
	var out: Array[Control] = [ShellTheme.button("Cancel", func(): shell.back())]
	var can: bool = _plan.get("valid", false) and _plan.get("affordable", false) and _sent < 0
	if main.free_play():
		var go := ShellTheme.button("Making it…" if _sent >= 0 else "Make this change", _do, "PrimaryButton")
		go.disabled = not can
		if go.disabled:
			go.tooltip_text = "Applying this change now." if _sent >= 0 else String(_plan.get("reason", "This change cannot be made here."))
		out.append(go)
		return out
	var words := "Change unavailable"
	if _sent >= 0:
		words = "Making it…"
	elif _plan.get("valid", false):
		words = "Spend %s Mana" % Part2Hud.mana_price(float(_plan.get("cost", 0.0))) if _plan.get("affordable", false) else "Not enough Mana"
	var b := ShellTheme.button(words, _do, "PrimaryButton")
	b.disabled = not can
	if b.disabled:
		b.tooltip_text = "Applying this change now." if _sent >= 0 else String(_plan.get("reason", ""))
		if b.tooltip_text == "":
			b.tooltip_text = "Wait until you have %s Mana (you earn Mana each year and from milestones)." % Part2Hud.mana_price(float(_plan.get("cost", 0.0)))
	out.append(b)
	return out


func _do() -> void:
	if _sent >= 0 or not _plan.get("valid", false) or not _plan.get("affordable", false):
		return
	_sent = _edits
	_sent_ms = Time.get_ticks_msec()
	_asked = int(main.state.get("edit_reply", {}).get("serial", 0))
	_trouble = ""
	main.sim.edit_resource(int(_plan["kind"]), int(_plan["good"]), bool(_plan["add"]), args["direction"], int(args.get("rings", 0)), _amount(_plan), int(_plan.get("group", -1)),
		float(_plan["cost"]), _edits)
	shell.refresh_page()
