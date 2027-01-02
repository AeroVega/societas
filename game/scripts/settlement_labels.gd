# Settlement names on the map. A town, a city or a great city shows its name from orbit down to
# the street; a village's name waits until the view is near (map_symbols.gd holds the ranges).
# Names are placed in rank order, a larger place first, each beside its own symbol and clear of
# every symbol and name already placed and of the interface's badges (the `taken` rectangles
# society_view.gd passes), so nothing overlaps and a crowded view shows the great places and
# drops the small ones. The layout is chosen ten times a second; each frame only moves the
# chosen names with their places, so a pan or a zoom does not shimmer. A name fades in and out.
class_name SettlementLabels
extends RefCounted

const LAYOUT_MS := 150
const MAX_NAMES := 44
const MAX_WATCHED := 18             # fewer in a world that is watched: the land, and its great places, come first
const FADE_PER_S := 7.0
const INK := Color(0.055, 0.04, 0.03, 0.92)

var view: Node                      # SocietyView
var overlay: Control
var _shown := {}                    # group id -> {label, anchor, offset, alpha, want, cell}
var _cand_ids := PackedInt32Array()
var _cand_cells := PackedInt32Array()
var _cand_names := PackedStringArray()
var _cand_peoples := PackedInt32Array()
var _cand_pop_norms := PackedFloat32Array()
var _cand_anchors := PackedVector3Array()
var _cands_key_int := 0
var _cands_guard := ""
var _size_cache := {}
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
	var cam_dist: float = view.main.rig.eye().length() - 1.0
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
			elif label.visible:
				label.visible = false
			continue
		if not label.visible:
			label.visible = true
		label.position = p + (s["offset"] as Vector2)
		var a := float(s["alpha"])
		if not is_equal_approx(label.modulate.a, a):
			label.modulate.a = a
		if float(s["want"]) > 0.0:
			taken.append(Rect2(label.position, label.size))
			taken.append(MapSymbols.screen_rect(p, float(s["sym"])))


func _clear() -> void:
	for s in _shown.values():
		(s["label"] as Node).queue_free()
	_shown.clear()
	_cand_ids.clear()
	_cand_cells.clear()
	_cand_names.clear()
	_cand_peoples.clear()
	_cand_pop_norms.clear()
	_cand_anchors.clear()
	_cands_key_int = 0
	_cands_guard = ""
	_size_cache.clear()


# The settlements that can have a name: every group of rank village and above that has one,
# with where each stands on the ground. Rebuilt when the groups, their names or the planet's land change.
func _refresh_candidates() -> void:
	var main: Node = view.main
	var guard := "%d|%d|%.3f|%d" % [int(main.state.get("version", -1)), int(main.region_view.close),
		view._exaggeration(), int(main.region_view.terrain_revision)]
	if guard == _cands_guard and not _cand_ids.is_empty():
		return
	_cands_guard = guard
	var known: Array = view._known()
	var res: Dictionary = main.sim.get_label_candidates(
		_cands_key_int, known[0], known[1], view._exaggeration(), main.region_view.close)
	if bool(res.get("unchanged", false)):
		return
	_cands_key_int = int(res.get("key", 0))
	_cand_ids = res.get("ids", PackedInt32Array())
	_cand_cells = res.get("cells", PackedInt32Array())
	_cand_names = res.get("names", PackedStringArray())
	_cand_peoples = res.get("peoples", PackedInt32Array())
	_cand_pop_norms = res.get("pop_norms", PackedFloat32Array())
	_cand_anchors = res.get("anchors", PackedVector3Array())


func _choose(cam: Camera3D, taken: Array[Rect2], screen: Rect2, cam_dist: float) -> void:
	_refresh_candidates()
	var want := {}
	var blocked: Array[Rect2] = []
	var font: Font = ThemeDB.fallback_font
	var screen_h := screen.size.y
	var cam_dir: Vector3 = view.main.rig.eye().normalized()
	var min_dot := maxf(0.25 if cam_dist < 0.25 else 0.0, 1.0 / (1.0 + cam_dist) - 0.03)
	var inner_screen := screen.grow(-4.0)
	var outer_screen := screen.grow(-2.0)
	if _size_cache.size() > 4096:
		_size_cache.clear()
	var nc := _cand_ids.size()
	var most := MAX_WATCHED if view.main.observing() else MAX_NAMES
	for ci in nc:
		if want.size() >= most:
			break
		var cell: int = _cand_cells[ci]
		if cam_dist > float(MapSymbols.NAME_RANGE[cell]):
			continue
		var anchor: Vector3 = _cand_anchors[ci]
		if anchor.dot(cam_dir) <= min_dot:
			continue
		var p: Vector2 = view._screen_point(cam, anchor)
		if p.x < -1e8 or not inner_screen.has_point(p):
			continue
		var sym := float(MapSymbols.SIZE[cell]) * screen_h * lerpf(0.9, 1.14, _cand_pop_norms[ci])
		# The symbol itself keeps its room (it fades into the models close in, the name stays).
		var sym_rect := MapSymbols.screen_rect(p, sym)
		var text: String = _cand_names[ci]
		if cell == 5:
			text = text.to_upper()
		var size_px: int = int(MapSymbols.NAME_FONT[cell])
		var skey := "%s|%d" % [text, size_px]
		var ts: Vector2
		if _size_cache.has(skey):
			ts = _size_cache[skey]
		else:
			ts = font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, size_px) + Vector2(6.0, 3.0)
			_size_cache[skey] = ts
		# Below the symbol first, then above, then to either side.
		var mid := sym_rect.get_center().y - p.y
		var offsets := [Vector2(-ts.x * 0.5, sym * 0.075 + 1.0), Vector2(-ts.x * 0.5, -sym * 0.925 - ts.y - 1.0),
			Vector2(sym * 0.5 + 2.0, mid - ts.y * 0.5), Vector2(-sym * 0.5 - 2.0 - ts.x, mid - ts.y * 0.5)]
		var chosen := Vector2(1e9, 1e9)
		for off: Vector2 in offsets:
			var r := Rect2(p + off, ts)
			if not outer_screen.encloses(r):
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
		var id: int = _cand_ids[ci]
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
		if lab.text != text:
			lab.text = text
		if int(s.get("size_px", -1)) != size_px:
			s["size_px"] = size_px
			lab.add_theme_font_size_override("font_size", size_px)
		var people_id: int = _cand_peoples[ci]
		if int(s.get("people", -999999)) != people_id:
			s["people"] = people_id
			var tone := Color(0.97, 0.94, 0.84).lerp(view.people_colour(people_id).lightened(0.5), 0.22)
			lab.add_theme_color_override("font_color", tone)
		s["anchor"] = anchor
		s["offset"] = chosen + Vector2(3.0, 1.5)
		s["want"] = 1.0
		s["cell"] = cell
		s["sym"] = sym
	for id in _shown.keys():
		if not want.has(id):
			(_shown[id] as Dictionary)["want"] = 0.0
