# Settlement names on the map. A town, a city or a great city shows its name from orbit down to
# the street; a village's name waits until the view is near (map_symbols.gd holds the ranges).
# Names are placed in rank order, a larger place first, each beside its own symbol and clear of
# every symbol and name already placed and of the interface's badges (the `taken` rectangles
# society_view.gd passes), so nothing overlaps and a crowded view shows the great places and
# drops the small ones. The layout is chosen ten times a second; each frame only moves the
# chosen names with their places, so a pan or a zoom does not shimmer. A name fades in and out.
class_name SettlementLabels
extends RefCounted

const LAYOUT_MS := 100
const MAX_NAMES := 44
const FADE_PER_S := 7.0
const INK := Color(0.055, 0.04, 0.03, 0.92)

var view: Node                      # SocietyView
var overlay: Control
var _shown := {}                    # group id -> {label, anchor, offset, alpha, want, cell}
var _cands: Array = []              # [{id, cell, name, anchor, size_px, people}], larger places first
var _cands_key := ""
var _cands_ms := -10000
var _layout_ms := -10000
var _last_ms := 0


func setup(society_view: Node, layer: Control) -> void:
	view = society_view
	overlay = layer


# Called each frame after the other labels have taken their room.
func place(cam: Camera3D, taken: Array[Rect2]) -> void:
	var now := Time.get_ticks_msec()
	var dt := minf(float(now - _last_ms) / 1000.0, 0.1) if _last_ms > 0 else 0.0
	_last_ms = now
	var main: Node = view.main
	if not main.state.get("has_planet", false):
		_clear()
		return
	var screen := view.get_viewport().get_visible_rect()
	var cam_dist: float = cam.global_position.length() - 1.0
	if now - _layout_ms >= LAYOUT_MS:
		_layout_ms = now
		_choose(cam, taken, screen, maxf(cam_dist, 1e-5))
	# Follow the chosen names; fade the others out.
	for id in _shown.keys():
		var s: Dictionary = _shown[id]
		var label: Label = s["label"]
		var p: Vector2 = view._screen_point(cam, s["anchor"])
		s["alpha"] = move_toward(float(s["alpha"]), float(s["want"]), dt * FADE_PER_S)
		if p.x < -1e8 or (float(s["alpha"]) <= 0.0 and float(s["want"]) <= 0.0):
			if float(s["want"]) <= 0.0 and float(s["alpha"]) <= 0.0:
				label.queue_free()
				_shown.erase(id)
			else:
				label.visible = false
			continue
		label.visible = true
		label.position = p + (s["offset"] as Vector2)
		label.modulate.a = float(s["alpha"])
		if float(s["want"]) > 0.0:
			taken.append(Rect2(label.position, label.size))
			taken.append(MapSymbols.screen_rect(p, float(s["sym"])))


func _clear() -> void:
	for s in _shown.values():
		(s["label"] as Node).queue_free()
	_shown.clear()
	_cands.clear()
	_cands_key = ""


# The settlements that can have a name: every group of rank village and above that has one,
# with where each stands on the ground. Rebuilt when the groups, their names or the planet's land change.
func _refresh_candidates() -> void:
	var main: Node = view.main
	var groups: Array = main.groups()
	var key := "%d|%d|%s|%.3f" % [groups.size(), main.state.get("society", {}).get("land_serial", 0), str(main.region_view.close), view._exaggeration()]
	var names := ""
	for g in groups:
		names += String(g.get("name", ""))
	key += "|" + str(names.hash())
	var now := Time.get_ticks_msec()
	if key == _cands_key and now - _cands_ms < 1500:
		return
	_cands_ms = now
	_cands_key = key
	var list: Array = []
	var dirs := PackedVector3Array()
	for g: Dictionary in groups:
		var cell := MapSymbols.cell_of(g)
		var place_name := String(g.get("name", ""))
		if place_name == "" or float(MapSymbols.NAME_RANGE[cell]) <= 0.0:
			continue
		list.append({"id": int(g["id"]), "cell": cell, "name": place_name, "pop": float(g.get("population", 0.0)),
			"people": int(g.get("people", 0)), "g": g})
		dirs.append(view.village_site(g))
	var known: Array = view._known()
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, view._exaggeration(), main.region_view.close)
	for i in list.size():
		list[i]["anchor"] = placed[i] if i < placed.size() else dirs[i]
	list.sort_custom(func(a, b): return a["cell"] > b["cell"] or (a["cell"] == b["cell"] and a["pop"] > b["pop"]))
	_cands = list


func _choose(cam: Camera3D, taken: Array[Rect2], screen: Rect2, cam_dist: float) -> void:
	_refresh_candidates()
	var want := {}
	var blocked: Array[Rect2] = []
	var font: Font = ThemeDB.fallback_font
	var main: Node = view.main
	var screen_h := screen.size.y
	for c in _cands:
		var cell: int = c["cell"]
		if cam_dist > float(MapSymbols.NAME_RANGE[cell]):
			continue
		var p: Vector2 = view._screen_point(cam, c["anchor"])
		if p.x < -1e8 or not screen.grow(-4.0).has_point(p):
			continue
		var sym := float(MapSymbols.SIZE[cell]) * screen_h * lerpf(0.9, 1.14, MapSymbols.pop_norm(c["g"]))
		# The symbol itself keeps its room (it fades into the models close in, the name stays).
		var sym_rect := MapSymbols.screen_rect(p, sym)
		var text: String = String(c["name"])
		if cell == 5:
			text = text.to_upper()
		var size_px: int = int(MapSymbols.NAME_FONT[cell])
		var ts := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, size_px) + Vector2(6.0, 3.0)
		# Below the symbol first, then above, then to either side.
		var mid := sym_rect.get_center().y - p.y
		var offsets := [Vector2(-ts.x * 0.5, sym * 0.075 + 1.0), Vector2(-ts.x * 0.5, -sym * 0.925 - ts.y - 1.0),
			Vector2(sym * 0.5 + 2.0, mid - ts.y * 0.5), Vector2(-sym * 0.5 - 2.0 - ts.x, mid - ts.y * 0.5)]
		var chosen := Vector2(1e9, 1e9)
		if want.size() < MAX_NAMES:
			for off: Vector2 in offsets:
				var r := Rect2(p + off, ts)
				if not screen.grow(-2.0).encloses(r):
					continue
				var clash := false
				for b in blocked:
					if r.intersects(b):
						clash = true
						break
				if not clash:
					for t in taken:
						if r.intersects(t.grow(2.0)):
							clash = true
							break
				if not clash:
					chosen = off
					blocked.append(r.grow(2.0))
					break
		blocked.append(sym_rect.grow(1.0))
		if chosen.x > 1e8:
			continue
		var id: int = c["id"]
		want[id] = true
		var s: Dictionary = _shown.get(id, {})
		if s.is_empty():
			var label := Label.new()
			label.mouse_filter = Control.MOUSE_FILTER_IGNORE
			label.add_theme_color_override("font_outline_color", INK)
			label.add_theme_constant_override("outline_size", 6 if cell >= 4 else 5)
			label.visible = false
			label.modulate.a = 0.0
			overlay.add_child(label)
			s = {"label": label, "alpha": 0.0}
			_shown[id] = s
		var lab: Label = s["label"]
		lab.text = text
		lab.add_theme_font_size_override("font_size", size_px)
		var tone := Color(0.97, 0.94, 0.84).lerp(view.people_colour(int(c["people"])).lightened(0.5), 0.22)
		lab.add_theme_color_override("font_color", tone)
		s["anchor"] = c["anchor"]
		s["offset"] = chosen + Vector2(3.0, 1.5)
		s["want"] = 1.0
		s["cell"] = cell
		s["sym"] = sym
	for id in _shown.keys():
		if not want.has(id):
			(_shown[id] as Dictionary)["want"] = 0.0
