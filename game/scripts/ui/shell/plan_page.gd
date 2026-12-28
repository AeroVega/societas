# Whole-game UI: one change to the land, before it is made. What it does, who
# it touches, what it costs, and what the game will then look for. Nothing is
# spent until the button at the foot is pressed.
#   args: plan (as SimCore.plan_resource gave it), direction, group (-1: open
#   land), place, rings (Sandbox: how much land at once)
extends ShellPage

const STOCK := 5
const WAIT_MS := 5000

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
	return "At %s. %s until you confirm." % [_where(), "Nothing changes" if main.free_play() else "Nothing is spent"]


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
		add_child(para(_trouble, ShellTheme.LOSS))
	if not _plan.get("valid", false):
		add_child(para(String(_plan.get("reason", "This can't be done here now.")), ShellTheme.LOSS))
		return
	var box := section("What changes")
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	for side in [["Now", _plan["before"], ShellTheme.regular()], ["After", _plan["after"], ShellTheme.bold()]]:
		var words := VBoxContainer.new()
		words.add_theme_constant_override("separation", 0)
		words.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		words.add_child(small(side[0]))
		words.add_child(ShellTheme.label(sentence(String(side[1])), ShellTheme.BODY, ShellTheme.TEXT, side[2]))
		row.add_child(words)
	box.add_child(row)
	box.add_child(small(String(_plan.get("summary", ""))))
	var wide: int = (_plan.get("cells", PackedVector3Array()) as PackedVector3Array).size()
	if wide > 1:
		box.add_child(small("%d districts change together." % wide))
	if not main.free_play():
		_price()
	_expected()
	_touched()
	_goal()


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


# What it is expected to do for their food, and when (SimCore.plan_resource: the simulation's own forecast).
func _expected() -> void:
	if not _plan.get("has_food", false):
		return
	var box := section("What to expect")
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
	if touched.is_empty():
		section("Who it touches").add_child(small("No one lives near enough to feel it."))
		return
	var box := section("Who it touches")
	for a in touched:
		var loses: bool = a.get("loses", false)
		var maybe: bool = a.get("maybe", false)
		var word := "Perhaps" if maybe else ("Loses" if loses else "Gains")
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 10)
		var w := ShellTheme.label(word, ShellTheme.BODY, ShellTheme.MUTED if maybe else (ShellTheme.LOSS if loses else ShellTheme.GAIN), ShellTheme.bold(), false)
		w.custom_minimum_size.x = 66
		w.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		row.add_child(w)
		row.add_child(para("%s: %s" % [sentence(String(a["place"])), String(a["how"])]))
		box.add_child(row)


# What it will be judged by, said before the Mana is spent.
func _goal() -> void:
	var said := goal(String(_plan.get("goal", "")), String(_plan.get("caveat", "")), main.mode_rules().get("earned_jump", false))
	if said != null:
		section("").add_child(said)


func _price() -> void:
	var cost := float(_plan.get("cost", 0.0))
	var box := section("What it costs")
	box.add_child(fact("This change", "%s Mana" % Part2Hud.mana_price(cost), ShellTheme.MANA))
	box.add_child(fact("You have", "%s Mana" % Part2Hud.mana_held(_have)))
	if _plan.get("affordable", false):
		box.add_child(fact("Left after", "%s Mana" % Part2Hud.mana_held(_have - cost)))
	else:
		box.add_child(fact("Still needed", "%s Mana" % Part2Hud.mana_price(ceilf((cost - _have) * 10.0) / 10.0), ShellTheme.LOSS))


func footer() -> Array[Control]:
	var out: Array[Control] = [ShellTheme.button("Don't", func(): shell.back())]
	var can: bool = _plan.get("valid", false) and _plan.get("affordable", false) and _sent < 0
	if main.free_play():
		var go := ShellTheme.button("Making it…" if _sent >= 0 else "Make this change", _do, "PrimaryButton")
		go.disabled = not can
		if go.disabled:
			go.tooltip_text = "Applying this change now." if _sent >= 0 else String(_plan.get("reason", "This change cannot be made here."))
		out.append(go)
		return out
	var words := "Making it…" if _sent >= 0 else ("Spend %s Mana" % Part2Hud.mana_price(float(_plan.get("cost", 0.0))) if _plan.get("affordable", false) else "Not enough Mana")
	var b := ShellTheme.button(words, _do, "PrimaryButton")
	b.disabled = not can
	if b.disabled:
		b.tooltip_text = "Applying this change now." if _sent >= 0 else ("Wait until you have %s Mana (you earn Mana each year and from milestones)." % Part2Hud.mana_price(float(_plan.get("cost", 0.0))) if not _plan.get("affordable", false) else String(_plan.get("reason", "This change cannot be made here.")))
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
