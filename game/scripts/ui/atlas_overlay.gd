# Historical Atlas map overlay: draws recorded paths (solid), known endpoint
# connections (dashed arcs — never implying an exact route), origin/descendant
# pins, abandoned-site markers, and zoom-adaptive non-overlapping labels over
# the living globe. Active ONLY while the Historical Atlas is open; zero cost
# during normal Chronicles play.
class_name AtlasOverlay
extends Control

const INK := Color(0.045, 0.036, 0.028, 0.90)
const GOLD := Color(0.98, 0.82, 0.44)
const GOLD_BRIGHT := Color(1.0, 0.92, 0.68)
const SEA_ARC := Color(0.54, 0.84, 0.95)
const DAUGHTER := Color(0.94, 0.72, 0.42)
const BRANCH := Color(0.84, 0.74, 0.96)
const FLOOD := Color(0.52, 0.80, 0.98)
const DIFFUSION := Color(0.58, 0.86, 0.64)
const CAUSAL := Color(0.98, 0.64, 0.38)
const ROUTE_LAND := Color(0.95, 0.80, 0.44)
const ROUTE_SEA := Color(0.52, 0.88, 0.82)
const RUIN := Color(0.84, 0.75, 0.62)
const PLANETARY_DIST := 0.35
const SETTLEMENT_DIST := 0.04

var view: SocietyView
var on_pick: Callable

var _active := false
var _dossier := {}
var _scrub_year := 1
var _focused_event := {}
var _cache_key := []

# Cached surface-projected 3D geometry (rebuilt only on subject/year/terrain change).
var _arcs: Array = []          # [{points: PackedVector3Array, colour, recorded_route, primary, across_water, role, label}]
var _pins: Array = []          # [{anchor: Vector3, dir: Vector3, kind, id, name, sub, role, priority, colour, alive}]
var _focus_anchor := Vector3.ZERO
var _focus_label := ""
var _origin_dir := Vector3.ZERO
var _origin_name := ""
var _hits: Array = []          # [{rect: Rect2, kind: String, id: Variant}]


func setup(society: SocietyView) -> void:
	view = society
	name = "AtlasOverlay"
	mouse_filter = Control.MOUSE_FILTER_STOP
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	visible = false


func set_atlas_state(dossier: Dictionary, scrub_year: int, focused_event := {}, pick_callback := Callable()) -> void:
	on_pick = pick_callback
	if dossier.is_empty() or not dossier.get("valid", false):
		clear()
		return
	_active = true
	visible = true
	_dossier = dossier
	_scrub_year = scrub_year
	_focused_event = focused_event
	_rebuild_geometry()
	queue_redraw()


func clear() -> void:
	_active = false
	visible = false
	_dossier = {}
	_focused_event = {}
	_cache_key = []
	_arcs.clear()
	_pins.clear()
	_hits.clear()
	_focus_anchor = Vector3.ZERO
	_focus_label = ""
	_origin_dir = Vector3.ZERO
	_origin_name = ""


func is_active() -> bool:
	return _active and visible


func _process(_delta: float) -> void:
	if not _active or not visible or view == null or view.main == null:
		return
	if view.main.interface_hidden:
		return
	var k := _geo_key()
	if k != _cache_key:
		_rebuild_geometry()
	queue_redraw()


func _geo_key() -> Array:
	var rv: RegionView = view.main.region_view
	return [
		String(_dossier.get("kind", "")),
		str(_dossier.get("key", _dossier.get("id", -1))),
		_scrub_year,
		String(_focused_event.get("source", "")),
		int(_focused_event.get("source_id", -1)),
		String(_focused_event.get("source_key", "")),
		rv.close if rv != null else false,
		snappedf(view._exaggeration(), 0.01),
		rv.terrain_revision if (rv != null and rv.close and rv.is_settled()) else 0,
	]


func _rebuild_geometry() -> void:
	_cache_key = _geo_key()
	_arcs.clear()
	_pins.clear()
	_focus_anchor = Vector3.ZERO
	_focus_label = ""
	_origin_dir = Vector3.ZERO
	_origin_name = ""
	if _dossier.is_empty() or view == null or view.main == null or view.main.sim == null:
		return

	var known := view._known()
	var near: bool = view.main.region_view.close
	var exag := view._exaggeration()
	var sim = view.main.sim

	# Collect raw pins to project in one batch call to sim.surface_points().
	var raw_pins: Array = []
	var pin_dirs := PackedVector3Array()
	var seen_pin := {}
	var add_pin := func(dir: Vector3, kind: String, id: Variant, pname: String, sub: String, role: String, prio: int, col: Color, alive := true):
		if dir == Vector3.ZERO or dir.length_squared() < 1e-8:
			return
		var pkey := "%s:%s:%s" % [kind, str(id), role]
		if seen_pin.has(pkey):
			return
		seen_pin[pkey] = true
		raw_pins.append({"dir": dir.normalized(), "kind": kind, "id": id, "name": pname, "sub": sub,
			"role": role, "priority": prio, "colour": col, "alive": alive})
		pin_dirs.append(dir.normalized())

	var skind := String(_dossier.get("kind", ""))
	var sid: Variant = String(_dossier.get("key", "")) if skind == "ruin" else int(_dossier.get("id", -1))
	var sname := String(_dossier.get("name", ""))
	var sdir: Vector3 = _dossier.get("direction", Vector3.ZERO)
	var syr := int(_dossier.get("year_num", 1))

	if skind == "settlement":
		add_pin.call(sdir, "settlement", sid, sname, "Yr %d" % syr, "subject", 100, GOLD_BRIGHT, true)
		var ancs: Array = _dossier.get("ancestors", [])
		for i in ancs.size():
			var a: Dictionary = ancs[i]
			if i == 0:
				_origin_dir = (a.get("direction", Vector3.ZERO) as Vector3).normalized()
				_origin_name = String(a.get("name", ""))
			var ak := "settlement" if bool(a.get("alive", true)) else "ruin"
			var aid: Variant = int(a["id"]) if ak == "settlement" else String(a.get("ruin_key", ""))
			add_pin.call(a.get("direction", Vector3.ZERO), ak, aid, String(a["name"]),
				"Origin · Yr %d" % int(a["year_num"]) if i == 0 else "Yr %d" % int(a["year_num"]),
				"origin" if i == 0 else "ancestor", 90 - i * 5, GOLD, bool(a.get("alive", true)))
		for d_item in _dossier.get("daughters", []):
			if int(d_item.get("year_num", 1)) > _scrub_year:
				continue
			add_pin.call(d_item.get("direction", Vector3.ZERO), "settlement", int(d_item["id"]),
				String(d_item["name"]), "Founded Yr %d" % int(d_item["year_num"]),
				"daughter", 75, SEA_ARC if bool(d_item.get("across_water", false)) else DAUGHTER, true)
		for rm in _dossier.get("related_ruins", []):
			if int(rm.get("year_num", 1)) > _scrub_year:
				continue
			add_pin.call(rm.get("direction", Vector3.ZERO), "ruin", String(rm.get("key", "")),
				String(rm["name"]), "Yr %d" % int(rm["year_num"]), "ruin", 80, RUIN, false)

	elif skind == "people":
		var heart: Vector3 = _dossier.get("heart", sdir)
		add_pin.call(sdir, "people", sid, sname, "Homeland · Yr %d" % syr, "subject", 100, GOLD_BRIGHT, bool(_dossier.get("alive", true)))
		if heart != Vector3.ZERO and sdir != Vector3.ZERO and heart.angle_to(sdir) > 0.01:
			add_pin.call(heart, "people", sid, sname + " heartland", "Present centre", "heart", 82, GOLD, true)
		var ancs: Array = _dossier.get("ancestors", [])
		for i in ancs.size():
			var a: Dictionary = ancs[i]
			if i == 0:
				_origin_dir = (a.get("direction", Vector3.ZERO) as Vector3).normalized()
				_origin_name = String(a.get("name", ""))
			add_pin.call(a.get("direction", Vector3.ZERO), "people", int(a["id"]), String(a["name"]),
				"Parent · Yr %d" % int(a["year_num"]) if i == 0 else "Yr %d" % int(a["year_num"]),
				"origin" if i == 0 else "ancestor", 90 - i * 5, GOLD, bool(a.get("alive", true)))
		for br in _dossier.get("branches", []):
			if int(br.get("year_num", 1)) > _scrub_year:
				continue
			add_pin.call(br.get("direction", Vector3.ZERO), "people", int(br["id"]), String(br["name"]),
				"Parted Yr %d" % int(br["year_num"]), "branch", 85, BRANCH, bool(br.get("alive", true)))
		for pl in _dossier.get("notable_places", []):
			if int(pl.get("year_num", 1)) > _scrub_year:
				continue
			add_pin.call(pl.get("direction", Vector3.ZERO), "settlement", int(pl["id"]), String(pl["name"]),
				"Yr %d" % int(pl["year_num"]), "place", 60, DAUGHTER, true)
		for rm in _dossier.get("ruins", []).slice(0, 8):
			if int(rm.get("year_num", 1)) > _scrub_year:
				continue
			add_pin.call(rm.get("direction", Vector3.ZERO), "ruin", String(rm.get("key", "")), String(rm["name"]),
				"Yr %d" % int(rm["year_num"]), "ruin", 65, RUIN, false)

	elif skind == "ruin":
		add_pin.call(sdir, "ruin", sid, sname, "Ended Yr %d" % syr, "subject_ruin", 100, RUIN, false)
		if bool(_dossier.get("group_alive", false)):
			var gdir: Vector3 = _dossier.get("group_direction", Vector3.ZERO)
			add_pin.call(gdir, "settlement", int(_dossier.get("group", -1)), String(_dossier.get("group_name", "")),
				"Relocated here", "daughter", 88, FLOOD, true)

	elif skind == "event":
		if bool(_dossier.get("has_place", false)):
			add_pin.call(sdir, "event", sid, sname, "Yr %d" % syr, "subject", 100, GOLD_BRIGHT, true)

	# Batch project all pin directions plus focused event.
	var focus_dir := Vector3.ZERO
	if not _focused_event.is_empty() and bool(_focused_event.get("has_place", false)):
		focus_dir = (_focused_event.get("direction", Vector3.ZERO) as Vector3).normalized()
		if focus_dir != Vector3.ZERO:
			pin_dirs.append(focus_dir)
			_focus_label = "Yr %d · %s" % [int(_focused_event.get("year_num", 1)), String(_focused_event.get("title", ""))]

	if not pin_dirs.is_empty():
		var pts: PackedVector3Array = sim.surface_points(known[0], known[1], pin_dirs, exag, near)
		for i in raw_pins.size():
			var p: Dictionary = raw_pins[i]
			p["anchor"] = pts[i] if i < pts.size() else p["dir"]
			_pins.append(p)
		if focus_dir != Vector3.ZERO and pts.size() > raw_pins.size():
			_focus_anchor = pts[raw_pins.size()]

	# Project links (recorded paths vs known endpoint arcs) filtered by scrubbed year.
	for lk in _dossier.get("links", []):
		if int(lk.get("year_num", 1)) > _scrub_year:
			continue
		var recorded: bool = bool(lk.get("recorded_route", false))
		var role := String(lk.get("role", ""))
		var across: bool = bool(lk.get("across_water", false))
		var col := _link_colour(role, recorded, across)
		if recorded:
			var raw_pts: PackedVector3Array = lk.get("points", PackedVector3Array())
			if raw_pts.size() < 2:
				continue
			var laid: PackedVector3Array = sim.surface_points(known[0], known[1], raw_pts, exag, near, 0.0002)
			_arcs.append({"points": laid, "colour": col, "recorded_route": true,
				"primary": bool(lk.get("primary", true)), "across_water": across, "role": role,
				"label": String(lk.get("label", ""))})
		else:
			var a: Vector3 = (lk.get("from", Vector3.ZERO) as Vector3).normalized()
			var b: Vector3 = (lk.get("to", Vector3.ZERO) as Vector3).normalized()
			if a == Vector3.ZERO or b == Vector3.ZERO or a.angle_to(b) < 1e-5:
				continue
			var ang := a.angle_to(b)
			var steps := clampi(int(ceil(ang * 48.0)), 14, 36)
			var dirs := PackedVector3Array()
			for i in steps + 1:
				dirs.append(a.slerp(b, float(i) / float(steps)).normalized())
			var laid: PackedVector3Array = sim.surface_points(known[0], known[1], dirs, exag, near, 0.0002)
			# Subtle spherical elevation for long endpoint arcs so they arch gracefully above terrain.
			var peak_lift := clampf(ang * 0.06, 0.0, 0.045)
			if peak_lift > 0.0003:
				for i in laid.size():
					var t := float(i) / float(maxi(1, laid.size() - 1))
					var lift := sin(PI * t) * peak_lift
					laid[i] = laid[i] + dirs[i] * lift
			_arcs.append({"points": laid, "colour": col, "recorded_route": false,
				"primary": bool(lk.get("primary", false)), "across_water": across, "role": role,
				"label": String(lk.get("label", ""))})


static func _link_colour(role: String, recorded: bool, across_water: bool) -> Color:
	if recorded:
		return ROUTE_SEA if across_water else ROUTE_LAND
	match role:
		"origin":
			return SEA_ARC if across_water else GOLD
		"daughter", "migration":
			return SEA_ARC if across_water else DAUGHTER
		"divergence":
			return SEA_ARC if across_water else BRANCH
		"flood_move":
			return FLOOD
		"diffusion":
			return DIFFUSION
		"causal":
			return CAUSAL
	return GOLD


func _has_point(point: Vector2) -> bool:
	if not _active or not visible:
		return false
	for h in _hits:
		if (h["rect"] as Rect2).has_point(point):
			return true
	return false


func _gui_input(event: InputEvent) -> void:
	if not _active or not visible:
		return
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		for h in _hits:
			if (h["rect"] as Rect2).has_point(event.position):
				if on_pick.is_valid():
					on_pick.call(String(h["kind"]), h["id"])
				accept_event()
				return


func _draw() -> void:
	_hits.clear()
	if not _active or not visible or view == null or view.main == null or view.main.rig == null:
		return
	if view.main.interface_hidden:
		return
	var main: Node = view.main
	var rig: CameraRig = main.rig
	var flat: bool = main.flat_map_active()
	var dist: float = main.view_dist()
	var scale_mode := "planetary" if dist > PLANETARY_DIST else ("settlement" if (not flat and dist <= SETTLEMENT_DIST) else "regional")
	var bounds := Rect2(Vector2.ZERO, size).grow(60.0)
	var reduced := UiMotion.reduced()
	var pulse := 0.5 if reduced else (0.5 + 0.5 * sin(Time.get_ticks_msec() / 420.0))

	# 1. Draw arcs and recorded paths.
	var cam_target: Vector3 = main.view_target_dir().normalized()
	for arc in _arcs:
		var pts3: PackedVector3Array = arc["points"]
		if pts3.size() < 2:
			continue
		var primary: bool = bool(arc["primary"])
		if scale_mode == "planetary" and not primary and String(arc["role"]) == "diffusion":
			continue
		# At settlement scale, keep the sky and rooftops serene: only draw immediate local links
		# (e.g. an old riverbank site beside the town), never towering overseas arcs.
		if scale_mode == "settlement":
			var end_a: Vector3 = pts3[0].normalized()
			var end_b: Vector3 = pts3[pts3.size() - 1].normalized()
			if end_a.angle_to(end_b) > 0.018 or cam_target.angle_to(end_a) > 0.025:
				continue
		var col: Color = arc["colour"]
		var recorded: bool = bool(arc["recorded_route"])
		var alpha := 0.92 if primary else (0.56 if scale_mode == "planetary" else 0.78)
		var width := (3.0 if primary else 2.2) if recorded else (2.5 if primary else 1.8)
		if scale_mode == "settlement":
			alpha *= 0.75
		if flat:
			if recorded:
				_draw_solid_path_flat(main.flat_map, pts3, Color(col, alpha), width, bounds)
			else:
				_draw_dashed_arc_flat(main.flat_map, pts3, Color(col, alpha), width, bounds)
		elif recorded:
			_draw_solid_path(rig, pts3, Color(col, alpha), width, bounds)
		else:
			_draw_dashed_arc(rig, pts3, Color(col, alpha), width, bounds)

	# 2. Draw pins sorted by priority (highest drawn last and labelled first).
	var sorted_pins := _pins.duplicate()
	sorted_pins.sort_custom(func(a, b): return int(a["priority"]) < int(b["priority"]))
	var placed_labels: Array[Rect2] = []
	# Reserve top bar and right workspace so labels never collide with panels.
	var shell: GameShell = view.main.ui.shell if (view.main.ui != null) else null
	var right_covered := shell.covered() if shell != null else 0.0
	var safe_rect := Rect2(14.0, GameShell.BAR + 14.0, maxf(100.0, size.x - right_covered - 28.0), maxf(100.0, size.y - GameShell.BAR - 28.0))
	var max_labels := 5 if scale_mode == "planetary" else (3 if scale_mode == "settlement" else 12)
	var label_candidates: Array = []

	for p in sorted_pins:
		var anchor: Vector3 = p["anchor"]
		if anchor == Vector3.ZERO or main.is_point_behind(anchor):
			continue
		var sp: Vector2 = main.point_on_screen(anchor)
		if not bounds.has_point(sp):
			continue
		var role := String(p["role"])
		var col: Color = p["colour"]
		var prio := int(p["priority"])
		if scale_mode == "planetary" and prio < 70:
			continue
		if scale_mode == "settlement":
			if role == "place":
				continue
			if role not in ["subject", "subject_ruin"] and cam_target.angle_to((p["dir"] as Vector3).normalized()) > 0.016:
				continue

		var rad := 7.0
		if role == "subject":
			rad = 11.0 if scale_mode != "settlement" else 15.0
			draw_arc(sp, rad + 4.0, 0.0, TAU, 36, Color(INK, 0.78), 4.5, true)
			draw_arc(sp, rad + 4.0, 0.0, TAU, 36, Color(GOLD_BRIGHT, 0.65 + 0.25 * pulse), 2.0, true)
			if scale_mode != "settlement":
				draw_circle(sp, rad * 0.52, INK, true, -1, true)
				draw_circle(sp, rad * 0.34, GOLD_BRIGHT, true, -1, true)
			for k in 4:
				var ang := float(k) * PI * 0.5
				var d := Vector2(cos(ang), sin(ang))
				draw_line(sp + d * (rad + 2.0), sp + d * (rad + 8.0), GOLD_BRIGHT, 1.8, true)
		elif role == "subject_ruin" or role == "ruin":
			var is_subj_ruin := role == "subject_ruin"
			var r := 10.5 if is_subj_ruin else (6.0 if scale_mode == "planetary" else 7.5)
			var pts := PackedVector2Array([sp + Vector2(0, -r), sp + Vector2(r, 0), sp + Vector2(0, r), sp + Vector2(-r, 0), sp + Vector2(0, -r)])
			if is_subj_ruin:
				var hr := r + 4.5
				var hpts := PackedVector2Array([sp + Vector2(0, -hr), sp + Vector2(hr, 0), sp + Vector2(0, hr), sp + Vector2(-hr, 0), sp + Vector2(0, -hr)])
				draw_polyline(hpts, Color(INK, 0.72), 4.0, true)
				draw_polyline(hpts, Color(GOLD_BRIGHT, 0.70 + 0.22 * pulse), 1.8, true)
			draw_polyline(pts, Color(INK, 0.85), 4.0, true)
			draw_polyline(pts, GOLD_BRIGHT if is_subj_ruin else col, 2.0 if is_subj_ruin else 1.7, true)
			draw_circle(sp, 2.4 if is_subj_ruin else 1.8, GOLD_BRIGHT if is_subj_ruin else col, true, -1, true)
			rad = r + (5.0 if is_subj_ruin else 3.0)
		elif role == "origin":
			rad = 9.0 if scale_mode != "planetary" else 7.5
			draw_circle(sp, rad, Color(INK, 0.85), true, -1, true)
			draw_arc(sp, rad, 0.0, TAU, 28, col, 2.0, true)
			# 4-point compass star for recorded origin.
			var star := PackedVector2Array([
				sp + Vector2(0, -rad * 0.82), sp + Vector2(rad * 0.24, -rad * 0.24),
				sp + Vector2(rad * 0.82, 0), sp + Vector2(rad * 0.24, rad * 0.24),
				sp + Vector2(0, rad * 0.82), sp + Vector2(-rad * 0.24, rad * 0.24),
				sp + Vector2(-rad * 0.82, 0), sp + Vector2(-rad * 0.24, -rad * 0.24),
			])
			draw_colored_polygon(star, GOLD_BRIGHT)
		else:
			rad = 5.5 if scale_mode == "planetary" else 7.0
			draw_circle(sp, rad, Color(INK, 0.85), true, -1, true)
			draw_arc(sp, rad, 0.0, TAU, 24, col, 2.0, true)
			if bool(p.get("alive", true)):
				draw_circle(sp, rad * 0.45, col, true, -1, true)

		if role != "subject" and role != "subject_ruin" and safe_rect.has_point(sp):
			_hits.append({"rect": Rect2(sp - Vector2(rad + 5.0, rad + 5.0), Vector2((rad + 5.0) * 2.0, (rad + 5.0) * 2.0)),
				"kind": String(p["kind"]), "id": p["id"]})
		label_candidates.append({"pin": p, "pos": sp, "rad": rad})

	# 3. Draw focused timeline event reticle.
	if _focus_anchor != Vector3.ZERO and not main.is_point_behind(_focus_anchor):
		var fp: Vector2 = main.point_on_screen(_focus_anchor)
		if bounds.has_point(fp):
			var r := 18.0 + 3.0 * pulse
			draw_arc(fp, r, 0.0, TAU, 36, Color(INK, 0.82), 5.0, true)
			draw_arc(fp, r, 0.0, TAU, 36, GOLD_BRIGHT, 2.2, true)
			if _focus_label != "" and safe_rect.has_point(fp):
				_draw_label_box(fp, _focus_label, GOLD_BRIGHT, placed_labels, safe_rect, true)

	# 4. Draw highest-priority non-overlapping labels.
	label_candidates.sort_custom(func(a, b): return int(a["pin"]["priority"]) > int(b["pin"]["priority"]))
	var drawn_labels := 0
	for item in label_candidates:
		if drawn_labels >= max_labels:
			break
		var p: Dictionary = item["pin"]
		var sp: Vector2 = item["pos"]
		if not safe_rect.has_point(sp):
			continue
		var txt := String(p["name"])
		if scale_mode != "planetary" and String(p.get("sub", "")) != "":
			txt = "%s · %s" % [txt, String(p["sub"])]
		var box := _draw_label_box(sp, txt, p["colour"], placed_labels, safe_rect, String(p["role"]) in ["subject", "subject_ruin"])
		if box.size.x > 0.0:
			drawn_labels += 1
			if String(p["role"]) not in ["subject", "subject_ruin"]:
				_hits.append({"rect": box, "kind": String(p["kind"]), "id": p["id"]})

	# 5. At settlement scale, show a quiet directional pointer when the origin lies beyond the local valley.
	if scale_mode == "settlement" and _origin_dir != Vector3.ZERO and _origin_name != "":
		var subj_dir: Vector3 = (_dossier.get("direction", Vector3.ZERO) as Vector3).normalized()
		if subj_dir != Vector3.ZERO and subj_dir.angle_to(_origin_dir) > 0.008:
			var km := roundi(subj_dir.angle_to(_origin_dir) * view._planet_km())
			var bearing := _compass_bearing(subj_dir, _origin_dir)
			var note := "Origin: %s · %s km %s" % [_origin_name, Part2Hud.num(km), bearing]
			var daughters_n := (_dossier.get("daughters", []) as Array).size()
			if daughters_n > 0:
				note += "  ·  %d daughter %s" % [daughters_n, "settlement" if daughters_n == 1 else "settlements"]
			var font := ShellTheme.medium()
			var fs := ShellTheme.px(ShellTheme.MIN_FONT)
			var w := font.get_string_size(note, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x + 24.0
			var h := maxf(30.0, fs + 11.0)
			var pill := Rect2(Vector2((safe_rect.position.x + safe_rect.end.x - w) * 0.5, safe_rect.end.y - h - 10.0), Vector2(w, h))
			draw_style_box(UiTheme._box(Color(ShellTheme.SURFACE, 0.94), Color(GOLD, 0.58), 5, 0), pill)
			var ty := pill.position.y + h * 0.5 + (font.get_ascent(fs) - font.get_descent(fs)) * 0.5
			draw_string(font, Vector2(pill.position.x + 12.0, ty), note, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, GOLD_BRIGHT)


# Seam-split solid path in 2D Equal Earth map coordinates (never streaks across +-180 deg).
func _draw_solid_path_flat(flat: FlatMapView, pts3: PackedVector3Array, col: Color, width: float, bounds: Rect2) -> void:
	for seg in MapProjection.split_polyline(pts3, flat.center_lon):
		var seg_pts := PackedVector2Array()
		for xy in seg:
			seg_pts.append(flat.map_to_screen(xy))
		if seg_pts.size() >= 2:
			draw_polyline(seg_pts, Color(INK, col.a * 0.85), width + 3.0, true)
			draw_polyline(seg_pts, col, width, true)
			var mid_i := seg_pts.size() / 2
			if mid_i > 0 and mid_i < seg_pts.size() and bounds.has_point(seg_pts[mid_i]):
				var a := seg_pts[mid_i - 1]
				var b := seg_pts[mid_i]
				if a.distance_to(b) > 4.0:
					var d := a.direction_to(b)
					var tip := a.lerp(b, 0.5)
					var head := PackedVector2Array([tip - d.rotated(0.55) * 9.0, tip, tip - d.rotated(-0.55) * 9.0])
					draw_polyline(head, Color(INK, col.a * 0.85), 4.5, true)
					draw_polyline(head, col, 2.0, true)


# Seam-split dashed endpoint arc in 2D Equal Earth map coordinates.
func _draw_dashed_arc_flat(flat: FlatMapView, pts3: PackedVector3Array, col: Color, width: float, bounds: Rect2) -> void:
	const DASH_PX := 11.0
	const GAP_PX := 8.0
	for seg in MapProjection.split_polyline(pts3, flat.center_lon):
		var screen_pts := PackedVector2Array()
		for xy in seg:
			screen_pts.append(flat.map_to_screen(xy))
		var accum := 0.0
		var drawing := true
		var arrow_pos := Vector2.ZERO
		var arrow_dir := Vector2.ZERO
		var mid_idx := screen_pts.size() / 2
		for i in screen_pts.size() - 1:
			var a := screen_pts[i]
			var b := screen_pts[i + 1]
			var seg_len := a.distance_to(b)
			if seg_len < 0.5:
				continue
			if not bounds.has_point(a) and not bounds.has_point(b):
				continue
			var dir := (b - a) / seg_len
			if i == mid_idx:
				arrow_pos = a.lerp(b, 0.5)
				arrow_dir = dir
			var pos := 0.0
			while pos < seg_len:
				var limit := DASH_PX if drawing else GAP_PX
				var step := minf(limit - accum, seg_len - pos)
				if drawing and step > 0.5:
					var p0 := a + dir * pos
					var p1 := a + dir * (pos + step)
					draw_line(p0, p1, Color(INK, col.a * 0.68), width + 1.8, true)
					draw_line(p0, p1, col, width, true)
				pos += step
				accum += step
				if accum >= limit - 0.01:
					accum = 0.0
					drawing = not drawing
		if arrow_dir != Vector2.ZERO and bounds.has_point(arrow_pos):
			var head := PackedVector2Array([arrow_pos - arrow_dir.rotated(0.56) * 8.5, arrow_pos, arrow_pos - arrow_dir.rotated(-0.56) * 8.5])
			draw_polyline(head, Color(INK, col.a * 0.85), 4.0, true)
			draw_polyline(head, col, 1.9, true)


func _draw_solid_path(rig: CameraRig, pts3: PackedVector3Array, col: Color, width: float, bounds: Rect2) -> void:
	var seg_pts := PackedVector2Array()
	for i in pts3.size():
		if rig.behind(pts3[i]):
			if seg_pts.size() >= 2:
				draw_polyline(seg_pts, Color(INK, col.a * 0.85), width + 3.0, true)
				draw_polyline(seg_pts, col, width, true)
			seg_pts.clear()
			continue
		var p: Vector2 = rig.screen_point(pts3[i])
		if not seg_pts.is_empty() and p.distance_to(seg_pts[-1]) > size.x * 0.65:
			if seg_pts.size() >= 2:
				draw_polyline(seg_pts, Color(INK, col.a * 0.85), width + 3.0, true)
				draw_polyline(seg_pts, col, width, true)
			seg_pts.clear()
		seg_pts.append(p)
	if seg_pts.size() >= 2:
		draw_polyline(seg_pts, Color(INK, col.a * 0.85), width + 3.0, true)
		draw_polyline(seg_pts, col, width, true)
		# Directional chevron near midpoint.
		var mid_i := seg_pts.size() / 2
		if mid_i > 0 and mid_i < seg_pts.size() and bounds.has_point(seg_pts[mid_i]):
			var a := seg_pts[mid_i - 1]
			var b := seg_pts[mid_i]
			if a.distance_to(b) > 4.0:
				var d := a.direction_to(b)
				var tip := a.lerp(b, 0.5)
				var head := PackedVector2Array([tip - d.rotated(0.55) * 9.0, tip, tip - d.rotated(-0.55) * 9.0])
				draw_polyline(head, Color(INK, col.a * 0.85), 4.5, true)
				draw_polyline(head, col, 2.0, true)


# Dashed arc for known endpoints where exact route is NOT recorded.
func _draw_dashed_arc(rig: CameraRig, pts3: PackedVector3Array, col: Color, width: float, bounds: Rect2) -> void:
	var screen_pts := PackedVector2Array()
	var valid := PackedByteArray()
	for i in pts3.size():
		if rig.behind(pts3[i]):
			screen_pts.append(Vector2.ZERO)
			valid.append(0)
		else:
			screen_pts.append(rig.screen_point(pts3[i]))
			valid.append(1)

	const DASH_PX := 11.0
	const GAP_PX := 8.0
	var accum := 0.0
	var drawing := true
	var arrow_pos := Vector2.ZERO
	var arrow_dir := Vector2.ZERO
	var mid_idx := pts3.size() / 2

	for i in pts3.size() - 1:
		if valid[i] == 0 or valid[i + 1] == 0:
			continue
		var a := screen_pts[i]
		var b := screen_pts[i + 1]
		var seg_len := a.distance_to(b)
		if seg_len < 0.5 or seg_len > size.x * 0.65:
			continue
		if not bounds.has_point(a) and not bounds.has_point(b):
			continue
		var dir := (b - a) / seg_len
		if i == mid_idx:
			arrow_pos = a.lerp(b, 0.5)
			arrow_dir = dir
		var pos := 0.0
		while pos < seg_len:
			var limit := DASH_PX if drawing else GAP_PX
			var step := minf(limit - accum, seg_len - pos)
			if drawing and step > 0.5:
				var p0 := a + dir * pos
				var p1 := a + dir * (pos + step)
				draw_line(p0, p1, Color(INK, col.a * 0.68), width + 1.8, true)
				draw_line(p0, p1, col, width, true)
			pos += step
			accum += step
			if accum >= limit - 0.01:
				accum = 0.0
				drawing = not drawing

	if arrow_dir != Vector2.ZERO and bounds.has_point(arrow_pos):
		var head := PackedVector2Array([arrow_pos - arrow_dir.rotated(0.56) * 8.5, arrow_pos, arrow_pos - arrow_dir.rotated(-0.56) * 8.5])
		draw_polyline(head, Color(INK, col.a * 0.85), 4.0, true)
		draw_polyline(head, col, 1.9, true)


func _draw_label_box(pos: Vector2, text: String, tint: Color, placed: Array[Rect2], safe: Rect2, highlight: bool) -> Rect2:
	var font := ShellTheme.heading_font() if highlight else ShellTheme.medium()
	var fs := ShellTheme.px(ShellTheme.MIN_FONT)
	var w := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x + 18.0
	var h := maxf(24.0, fs + 9.0)
	for dy in [-28.0, 26.0, -54.0, 52.0]:
		var box := Rect2(pos + Vector2(-w * 0.5, dy - h * 0.5), Vector2(w, h))
		if not safe.encloses(box):
			continue
		if placed.any(func(r: Rect2): return box.grow(4.0).intersects(r)):
			continue
		placed.append(box)
		var border := Color(tint, 0.78 if highlight else 0.45)
		draw_style_box(UiTheme._box(Color(ShellTheme.SURFACE, 0.94), border, 4, 0), box)
		var ty := box.position.y + h * 0.5 + (font.get_ascent(fs) - font.get_descent(fs)) * 0.5
		draw_string(font, Vector2(box.position.x + 9.0, ty), text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, GOLD_BRIGHT if highlight else ShellTheme.TEXT)
		return box
	return Rect2()


static func _compass_bearing(from_dir: Vector3, to_dir: Vector3) -> String:
	var f := RegionView.frame_at(from_dir)
	var north: Vector3 = f[1]
	var east: Vector3 = f[2]
	var delta := to_dir - from_dir * from_dir.dot(to_dir)
	if delta.length_squared() < 1e-10:
		return ""
	delta = delta.normalized()
	var ang := atan2(delta.dot(east), delta.dot(north))
	var idx := posmod(roundi(ang / (PI * 0.25)), 8)
	return ["N", "NE", "E", "SE", "S", "SW", "W", "NW"][idx]
