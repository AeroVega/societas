# Simulation First: how the record and the news read to someone who watches. The simulation writes some of
# its history as income ("Mana +15: Beyond the homeland"); told here, such an entry is what happened, and the
# ones that are only accounts are left out. With the management layer on (main.gd, managing) nothing changes.
extends RefCounted

const MANA := 5            # RecordKind
const NEWS_MANA := 3       # InterruptKind
# What an entry of each kind tells about the course of a world (RecordKind): those left out tell little by themselves.
const WEIGHT := {0: 3.0, 3: 3.0, 5: 3.5, 6: 1.5, 7: 1.0, 9: 4.0, 10: 4.5, 11: 1.5, 12: 6.0, 13: 4.0, 14: 3.0, 15: 5.0, 19: 2.5, 20: 4.5, 21: 4.0, 22: 3.0, 23: 3.5}
const AGE := 4.0              # points the oldest entry of a history loses against one of today
const A_KIND := 2             # at most this many of one kind


# The title without what it paid.
static func title_of(e: Dictionary) -> String:
	var text := String(e.get("title", ""))
	if text.begins_with("Mana +") and ": " in text:
		text = text.substr(text.find(": ") + 2)
	return text.left(1).to_upper() + text.substr(1)


static func cause_of(e: Dictionary) -> String:
	var text := String(e.get("cause", ""))
	return "" if text.begins_with("History gives you mana") else text


# Whether an entry of the record is history, rather than an account of Mana or a promise made for it.
static func tells(e: Dictionary) -> bool:
	return int(e.get("kind", -1)) != MANA or String(e.get("title", "")).begins_with("Mana +")


# The entries that say most about how the world came to be as it is, the newest first: the weightiest of the
# record, lately before long ago, no one kind of them crowding out the rest, and always how it began.
static func turning_points(record: Array, now: float, most: int) -> Array:
	var ranked: Array = []
	var first := {}
	for e in record:
		var w := float(WEIGHT.get(int(e["kind"]), 0.0))
		if w <= 0.0 or not tells(e) or " joins " in String(e["title"]):
			continue
		if int(e["kind"]) == 0 and (first.is_empty() or float(e["years"]) < float(first["years"])):
			first = e
			continue
		ranked.append([w - AGE * (now - float(e["years"])) / maxf(now, 1.0), e])
	ranked.sort_custom(func(a, b): return [a[0], int(a[1]["id"])] > [b[0], int(b[1]["id"])])
	var out: Array = [] if first.is_empty() else [first]
	var of_kind := {}
	for r in ranked:
		if out.size() >= most:
			break
		var kind := int(r[1]["kind"])
		if int(of_kind.get(kind, 0)) >= A_KIND:
			continue
		of_kind[kind] = int(of_kind.get(kind, 0)) + 1
		out.append(r[1])
	out.sort_custom(func(a, b): return [float(a["years"]), int(a["id"])] > [float(b["years"]), int(b["id"])])
	return out


# --- The chronicle (sim/digest.h): what a watcher is shown of the record ------------------------------

const MATTERS := 4.0      # the weight a moment needs to be shown unasked (digest::kConsequential)
const ALSO := 3.0         # and at the slow speeds, where there is room for less


# "Year 412", or "Years 402 to 412" for a gathering.
static func years_of(m: Dictionary) -> String:
	var last := Game.part2_year(float(m.get("last_years", m.get("years", 0.0))))
	var first := Game.part2_year(float(m.get("first_years", m.get("years", 0.0))))
	var word := Game.part2_year_word()
	word = word.substr(0, 1).to_upper() + word.substr(1)
	return "%s %d" % [word, last] if first == last else "%ss %d to %d" % [word, first, last]


# How many entries are gathered under one, said after its words; "" for a single one.
static func and_more(m: Dictionary) -> String:
	var n := int(m.get("count", 1)) - 1
	return "" if n <= 0 else "  (+%d alike)" % n
