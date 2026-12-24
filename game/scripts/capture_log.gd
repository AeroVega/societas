# "TIMING <what> ms=<since the last line> at_ms=<since the engine started>", so that a
# capture run shows where its time went.
extends RefCounted

static var _last := 0


static func mark(what: String) -> void:
	var now := Time.get_ticks_msec()
	print("TIMING %s ms=%d at_ms=%d" % [what, now - _last, now])
	_last = now
