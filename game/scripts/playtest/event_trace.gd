# What the game did and why, newest last: time stopping and starting, what a click hit, where the
# camera was sent, the speed. Always kept (a few hundred short entries), so a bug bundle holds the
# minutes before it. Nothing reads it back into the game.
class_name EventTrace
extends RefCounted

signal added

const KEEP := 400

var entries: Array = []   # [{ms, at, era, kind, text}]


func add(kind: String, text: String, era: float) -> void:
	entries.append({"ms": Time.get_ticks_msec(), "at": Time.get_time_string_from_system(), "era": era, "kind": kind, "text": text})
	if entries.size() > KEEP:
		entries = entries.slice(entries.size() - KEEP)
	added.emit()


# Who asked, from the script call stack: "flame_panel.gd:98 open < part2_hud.gd:371 toggle_flame".
# `passing` are the functions every such call goes through. Empty in a build without call stacks.
static func caller(passing: Array) -> String:
	var out := PackedStringArray()
	for frame in get_stack():
		var file := String(frame["source"]).get_file()
		if file == "event_trace.gd" or file == "playtest_tools.gd" or (out.is_empty() and String(frame["function"]) in passing):
			continue
		out.append("%s:%d %s" % [file, frame["line"], frame["function"]])
		if out.size() == 3:
			break
	return " < ".join(out)


static func line(e: Dictionary) -> String:
	var when := "year %.3f" % (float(e["era"]) + 1.0) if float(e["era"]) >= 0.0 else "before the people"
	return "%s  %10d ms  %s  %-6s %s" % [e["at"], e["ms"], when, e["kind"], e["text"]]


func text() -> String:
	return "\n".join(entries.map(line)) + "\n"
