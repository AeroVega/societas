# Whole-game UI: one change to the land, before it is made. What it does, who
# it touches, what it costs, and what the game will then look for. Nothing is
# spent until the button at the foot is pressed.
#   args: plan (as SimCore.plan_resource gave it), direction, group (-1: open
#   land), place, rings (Sandbox: how much land at once)
extends ShellPage

const STOCK := 5

var _plan := {}
var _sent := -1          # the edits counted when it was sent
var _sent_ms := 0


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
	return [society().get("season", 0), society().get("resource_edits", 0), _sent >= 0 and Time.get_ticks_msec() - _sent_ms > 5000]


func marks() -> Array:
	return [{"group": int(args["group"]), "name": _where()}] if int(args["group"]) >= 0 else [{"direction": args["direction"], "name": sentence(_place())}]


func build() -> void:
	var edits := int(society().get("resource_edits", 0))
	if _sent >= 0:
		if edits > _sent:
			_sent = -1
			if main.free_play():   # one change after another: back to the land
				main.ui.flash("Done. Watch what they make of it.")
				shell.back.call_deferred()
				return
			main.set_paused(true, "your change is made; let time run to see what comes of it")
			shell.open.call_deferred("generations", {"made": true}, "replace")
			return
		if Time.get_ticks_msec() - _sent_ms > 5000:
			_sent = -1
			main.ui.flash("The change was not made.")
	# Planned again each time: the price and who it touches stay current.
	var p: Dictionary = args["plan"]
	_plan = main.sim.plan_resource(int(p["kind"]), int(p["good"]), bool(p["add"]), args["direction"], int(args.get("rings", 0)), _amount(p), int(p.get("group", -1)))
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
	_touched()
	_followed()
	if not main.free_play():
		_price()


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


# What earns the jump, said before the Mana is spent (sim/modes.h: kGoodsGain, kGoodsLoss, kFindSeasons).
func _followed() -> void:
	var box := section("What the game will look for")
	var good: String = {0: "timber", 2: "salt", 3: "fish", 6: "grain", 7: "wild food"}.get(int(_plan["kind"]), "")
	if int(_plan["kind"]) == 4:
		box.add_child(para("Whether a place near here comes to keep it, within fifteen years." if _plan["add"]
			else "Whether, in two years, they live on without it."))
	elif int(_plan["kind"]) == 1 and _plan["add"]:
		box.add_child(para("Whether anyone finds it, within fifteen years."))
	elif good == "":
		box.add_child(para("Whether, in two years, they live on without it."))
	elif _plan["add"]:
		box.add_child(para("Whether, in two years, the places there make at least a tenth more %s than they do now." % good))
	else:
		box.add_child(para("Whether, in two years, they make at least a quarter less %s and live on without it." % good))
	if main.mode_rules().get("earned_jump", false):
		box.add_child(small("If it holds you earn 1 Acumen and may let 30 years pass, once, when you choose. If it doesn't, nothing more is lost."))


func _price() -> void:
	var cost := float(_plan.get("cost", 0.0))
	var have := float(society().get("mana", 0.0))
	var box := section("What it costs")
	box.add_child(fact("This change", "%s Mana" % Part2Hud.mana_price(cost), ShellTheme.MANA))
	if _plan.get("affordable", false):
		box.add_child(fact("Left after", "%s Mana" % Part2Hud.mana_held(have - cost)))
	else:
		box.add_child(fact("You have", "%s Mana" % Part2Hud.mana_held(have), ShellTheme.LOSS))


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
	_sent = int(society().get("resource_edits", 0))
	_sent_ms = Time.get_ticks_msec()
	main.sim.edit_resource(int(_plan["kind"]), int(_plan["good"]), bool(_plan["add"]), args["direction"], int(args.get("rings", 0)), _amount(_plan), int(_plan.get("group", -1)))
	shell.refresh_page()
