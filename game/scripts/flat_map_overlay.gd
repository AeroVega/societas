# Scale-adaptive 2D cartographic vector overlay for FlatMapView.
# Draws peoples' names, ranked living settlements, understated weathered-stone
# abandoned sites, seam-split trade/contact routes, and a calibrated dark/gold
# cartographic scale bar + lat/lon readout. Completely idle when 2D map is off.
class_name FlatMapOverlay
extends Control

const INK := Color(0.05, 0.04, 0.03, 0.92)
const GOLD := Color(0.86, 0.72, 0.42)
const GOLD_BRIGHT := Color(0.98, 0.86, 0.54)
const RUIN_STONE := Color(0.76, 0.72, 0.64)
const RUIN_BURNED := Color(0.60, 0.55, 0.50)
const RUIN_FLOOD := Color(0.70, 0.76, 0.78)
const HUNGER_RED := Color(0.94, 0.34, 0.26)

var main: Node
var flat_map: FlatMapView

# Cached snapshot vectors (rebuilt only when snapshot version / planet changes).
var _cache_key := []
var _settlements: Array = []   # [{id, dir, name, people, cell, pop, pop_norm, hunger, food_year, farming}]
var _ruins: Array = []         # [{dir, kind, cause, stage, burned, atlas_key, record, raw}]
var _peoples: Array = []       # [{id, name, dir, pop, colour}]
var _routes: Array = []        # [{points: PackedVector3Array, state: int, war: bool, colour: Color, volume: float, contact: Dictionary}]
var _trade_paths: Array = []   # [{points: PackedVector3Array, colour: Color, width: float, volume: float}]
var _limit_pulse := 0.0
var _hover_ruin_dir := Vector3.ZERO
var _mouse_active := false
var _last_mouse := Vector2(-1.0, -1.0)


func setup(main_node: Node, flat: FlatMapView) -> void:
	main = main_node
	flat_map = flat
	name = "FlatMapOverlay"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)


func _input(event: InputEvent) -> void:
	if flat_map == null or not flat_map.active:
		return
	if event is InputEventMouseMotion:
		var mp: Vector2 = (event as InputEventMouseMotion).position
		if _last_mouse.x >= 0.0 and mp.distance_squared_to(_last_mouse) > 4.0:
			_mouse_active = true
		_last_mouse = mp


func clear_cache() -> void:
	_cache_key = []
	_settlements.clear()
	_ruins.clear()
	_peoples.clear()
	_routes.clear()
	_trade_paths.clear()
	_mouse_active = false


func pulse_zoom_limit() -> void:
	_limit_pulse = 1.0
	queue_redraw()


func _process(delta: float) -> void:
	if flat_map == null or not flat_map.active:
		return
	if _limit_pulse > 0.0:
		_limit_pulse = maxf(0.0, _limit_pulse - delta * 0.65)
	_ensure_cache()
	queue_redraw()


func _ensure_cache() -> void:
	if main == null or not main.state.get("has_planet", false):
		return
	var locked: bool = main.state.get("locked", false)
	var so: Dictionary = main.state.get("society", {})
	var key := [
		int(main.state.get("planet_serial", -1)),
		locked,
		int(so.get("group_count", 0)),
		int(so.get("season", 0)),
		int(so.get("marks_key", 0)),
		int(so.get("contacts_key", 0)),
		int(main.state.get("version", -1)) if main.state.get("paused", false) else 0,
	]
	if key == _cache_key:
		return
	_cache_key = key
	_settlements.clear()
	_ruins.clear()
	_peoples.clear()
	_routes.clear()
	_trade_paths.clear()
	if not locked:
		return

	# Living settlements, sorted largest/highest-rank first so hierarchy & labels are deterministic.
	var groups: Array = main.groups()
	for g in groups:
		var dir: Vector3 = g.get("direction", Vector3.ZERO)
		if dir.length_squared() < 1e-10:
			continue
		var cell := MapSymbols.cell_of(g)
		_settlements.append({
			"id": int(g["id"]),
			"dir": dir.normalized(),
			"name": String(g.get("name", "")),
			"people": int(g.get("people", 0)),
			"cell": cell,
			"pop": float(g.get("population", 0.0)),
			"pop_norm": MapSymbols.pop_norm(g),
			"hunger": float(g.get("hunger", 0.0)),
			"food_year": float(g.get("food_year", 1.0)),
			"farming": bool(g.get("farming", false)),
		})
	_settlements.sort_custom(func(a, b):
		if int(a["cell"]) != int(b["cell"]):
			return int(a["cell"]) > int(b["cell"])
		return float(a["pop"]) > float(b["pop"]))

	# Abandoned sites / ruins.
	for m in so.get("marks", []):
		if not SocietyView.ruin_drawn(m):
			continue
		var dir: Vector3 = m.get("direction", Vector3.ZERO)
		if dir.length_squared() < 1e-10:
			continue
		_ruins.append({
			"dir": dir.normalized(),
			"kind": int(m.get("kind", 0)),
			"cause": int(m.get("cause", 0)),
			"stage": int(m.get("stage", 0)),
			"burned": bool(m.get("burned", false)),
			"raw": m,
		})

	# Peoples' display centres (largest settlement of each living people).
	var best_by_people := {}
	for s in _settlements:
		var pid := int(s["people"])
		if not best_by_people.has(pid):
			best_by_people[pid] = s
	for p in so.get("peoples", []):
		var pid := int(p["id"])
		if not best_by_people.has(pid):
			continue
		var lead: Dictionary = best_by_people[pid]
		_peoples.append({
			"id": pid,
			"name": Part2Hud.chip_name(p),
			"dir": lead["dir"],
			"pop": float(p.get("population", lead["pop"])),
			"colour": SocietyView.people_colour(pid),
		})
	_peoples.sort_custom(func(a, b): return float(a["pop"]) > float(b["pop"]))

	# Inter-people contact / trade / war routes.
	for c in so.get("contacts", []):
		var pts: PackedVector3Array = c.get("path", PackedVector3Array())
		if pts.size() < 2:
			continue
		var war: bool = bool(c.get("war", false))
		var st := clampi(int(c.get("state", 0)), 0, 2)
		var col := Color(1.0, 0.36, 0.28, 0.72) if (war or st == 2) else (Color(0.96, 0.80, 0.44, 0.62) if st == 1 else Color(0.82, 0.78, 0.68, 0.34))
		_routes.append({"points": pts, "state": st, "war": war, "colour": col, "contact": c})

	# Goods trade routes (major links only at map scale).
	for r in main.sim.get_trade_routes(1.0, false):
		var pts: PackedVector3Array = r.get("path", PackedVector3Array())
		if pts.size() < 2:
			continue
		var vol := float(r.get("arrived_last", 0.0))
		var good := int(r.get("good", 0))
		var col: Color = TradeView.GOOD_COLOURS[posmod(good, TradeView.GOOD_COLOURS.size())]
		_trade_paths.append({"points": pts, "colour": col, "volume": vol, "from": int(r.get("from", -1)), "to": int(r.get("to", -1))})
	_trade_paths.sort_custom(func(a, b): return float(a["volume"]) > float(b["volume"]))


func settlements_cache() -> Array:
	_ensure_cache()
	return _settlements


func ruins_cache() -> Array:
	_ensure_cache()
	return _ruins


func routes_cache() -> Array:
	_ensure_cache()
	return _routes


func trade_paths_cache() -> Array:
	_ensure_cache()
	return _trade_paths


func _draw() -> void:
	if flat_map == null or not flat_map.active or main == null or main.interface_hidden:
		return
	var z := flat_map.zoom_scale
	var bounds := Rect2(Vector2.ZERO, size).grow(32.0)
	var atlas_open: bool = main.society_view != null and main.society_view.atlas_overlay != null and main.society_view.atlas_overlay.is_active()
	var locked: bool = main.state.get("locked", false)

	if locked:
		# 1. Seam-split trade & contact routes (scale-filtered).
		if Game.settings.show_routes:
			_draw_routes(z, bounds, atlas_open)

		# 2. Understated abandoned sites / ruins (hidden at planet scale, muted stone at regional scale).
		if z >= 2.6:
			_draw_ruins(z, bounds, atlas_open)

		# 3. Ranked living settlements (scale-filtered).
		_draw_settlements(z, bounds, atlas_open)

		# 4. Highlighted route (hover focus or workspace pinned focus).
		_draw_focus_paths(bounds)

		# 5. Scale-appropriate labels (stepped back while Atlas is active).
		if Game.settings.show_labels and not atlas_open:
			_draw_labels(z)

	# 6. Cartographic scale bar + lat/lon + zoom-limit cue at bottom-left.
	_draw_cartographic_footer()


func _draw_routes(z: float, bounds: Rect2, atlas_open: bool) -> void:
	var dim := 0.32 if atlas_open else 1.0
	var max_trade := 14 if z < 2.5 else (42 if z < 8.0 else 110)
	var drawn := 0
	for tr in _trade_paths:
		if drawn >= max_trade:
			break
		if z < 2.5 and float(tr["volume"]) < 25.0:
			continue
		var col: Color = tr["colour"]
		var alpha := (0.34 if z < 3.0 else 0.48) * dim
		var w := 1.4 if z < 4.0 else 1.9
		_draw_seam_split_polyline(tr["points"], Color(col, alpha), w, bounds)
		drawn += 1
	for r in _routes:
		var col: Color = r["colour"]
		var alpha := col.a * dim
		var w := 2.2 if bool(r["war"]) else (1.7 if int(r["state"]) == 1 else 1.2)
		_draw_seam_split_polyline(r["points"], Color(col, alpha), w, bounds)


func _draw_focus_paths(bounds: Rect2) -> void:
	if main.society_view == null:
		return
	for src in [main.society_view.pinned_focus, main.society_view._focus]:
		if src is Dictionary and not src.is_empty():
			var pts: PackedVector3Array = src.get("path", PackedVector3Array())
			if pts.size() >= 2:
				var col: Color = src.get("colour", GOLD_BRIGHT)
				_draw_seam_split_polyline(pts, Color(INK, 0.85), 5.0, bounds)
				_draw_seam_split_polyline(pts, col, 2.6, bounds)


func _draw_seam_split_polyline(dirs: PackedVector3Array, col: Color, width: float, bounds: Rect2) -> void:
	var segs := MapProjection.split_polyline(dirs, flat_map.center_lon)
	for seg in segs:
		var pts := PackedVector2Array()
		var any_in := false
		for xy in seg:
			var sp := flat_map.map_to_screen(xy)
			pts.append(sp)
			if bounds.has_point(sp):
				any_in = true
		if any_in and pts.size() >= 2:
			draw_polyline(pts, col, width, true)


func _draw_ruins(z: float, bounds: Rect2, atlas_open: bool) -> void:
	var alpha_scale := (0.45 if atlas_open else 1.0) * clampf((z - 2.6) / 3.0, 0.0, 1.0)
	if alpha_scale <= 0.02:
		return
	var focus_dir: Vector3 = main.society_view._focus_ruin_dir if main.society_view != null else Vector3.ZERO
	var r := 3.6 if z < 8.0 else 4.6
	for m in _ruins:
		var dir: Vector3 = m["dir"]
		var sp := flat_map.project(dir)
		if sp.x < -1e8 or not bounds.has_point(sp):
			continue
		var focused := focus_dir != Vector3.ZERO and dir.dot(focus_dir) > 0.99995
		var stage := int(m["stage"])
		var fade := clampf(1.0 - float(stage) * 0.14, 0.34, 0.85) * alpha_scale
		var tone := GOLD_BRIGHT if focused else (RUIN_BURNED if bool(m["burned"]) else (RUIN_FLOOD if int(m["cause"]) == 2 else RUIN_STONE))
		var rr := (r + 1.6) if focused else r
		var pts := PackedVector2Array([sp + Vector2(0, -rr), sp + Vector2(rr, 0), sp + Vector2(0, rr), sp + Vector2(-rr, 0), sp + Vector2(0, -rr)])
		draw_polyline(pts, Color(INK, (0.9 if focused else 0.65) * fade), 2.8 if focused else 2.0, true)
		draw_polyline(pts, Color(tone, 0.96 if focused else fade), 1.6 if focused else 1.15, true)


func _draw_settlements(z: float, bounds: Rect2, atlas_open: bool) -> void:
	var alpha := 0.52 if atlas_open else 1.0
	var selected_id: int = main.ui.shell.place_shown() if (main.ui != null and main.ui.shell != null) else -1
	# Draw lowest rank first so cities & towns sit cleanly on top.
	for i in range(_settlements.size() - 1, -1, -1):
		var s: Dictionary = _settlements[i]
		var cell := int(s["cell"])
		var id := int(s["id"])
		var is_sel := id == selected_id
		# Scale-appropriate visibility hierarchy.
		if not is_sel:
			if z < 2.2 and cell < 3:
				continue
			if z < 5.5 and cell < 2:
				continue
			if z < 11.0 and cell in [0, 7]:
				continue
		var sp := flat_map.project(s["dir"])
		if sp.x < -1e8 or not bounds.has_point(sp):
			continue
		var pcol := SocietyView.people_colour(int(s["people"])).lightened(0.18)
		var hungry := float(s["hunger"]) > 0.1
		var thin := not hungry and float(s["food_year"]) < 0.95
		var rad := 2.4
		if cell == 5:
			rad = 6.2 if z >= 4.0 else 5.2
		elif cell == 4:
			rad = 4.8 if z >= 4.0 else 4.0
		elif cell == 3:
			rad = 3.7 if z >= 4.0 else 3.0
		elif cell == 2:
			rad = 2.6 if z >= 8.0 else 2.1
		else:
			rad = 1.9
		var fill := HUNGER_RED if hungry else (Color(0.98, 0.86, 0.56) if cell >= 4 else pcol.lerp(Color(0.96, 0.90, 0.74), 0.35))
		var rim := HUNGER_RED if hungry else (Color(1.0, 0.58, 0.20) if thin else (GOLD_BRIGHT if cell >= 4 else Color(0.92, 0.84, 0.66)))
		if cell >= 4:
			# Cities & Great Cities: dark obsidian medallion + burnished gold ring + bright core.
			draw_circle(sp, rad + 1.4, Color(INK, 0.90 * alpha), true, -1, true)
			draw_circle(sp, rad, Color(fill, alpha), true, -1, true)
			draw_arc(sp, rad + 0.6, 0.0, TAU, 24, Color(rim, 0.95 * alpha), 1.6 if cell == 5 else 1.2, true)
			if cell == 5:
				draw_circle(sp, rad * 0.36, Color(INK, 0.88 * alpha), true, -1, true)
		elif cell == 3:
			# Towns: framed crisp square-diamond / circle marker.
			draw_circle(sp, rad + 1.2, Color(INK, 0.85 * alpha), true, -1, true)
			draw_circle(sp, rad, Color(fill, 0.94 * alpha), true, -1, true)
			draw_arc(sp, rad, 0.0, TAU, 18, Color(rim, 0.82 * alpha), 1.1, true)
		else:
			# Villages, hamlets, camps, bands: understated dot with dark halo.
			draw_circle(sp, rad + 0.9, Color(INK, 0.75 * alpha), true, -1, true)
			draw_circle(sp, rad, Color(fill, 0.85 * alpha), true, -1, true)


func _draw_labels(z: float) -> void:
	var shell: GameShell = main.ui.shell if (main.ui != null) else null
	var right_cov := shell.covered() if shell != null else 0.0
	var left_cov := 0.0
	if main.ui != null and main.ui.layers != null and main.ui.layers.visible:
		left_cov = main.ui.layers.size.x + GameShell.EDGE + 8.0
	var safe := Rect2(
		maxf(14.0, left_cov),
		GameShell.BAR + 14.0,
		maxf(120.0, size.x - maxf(14.0, left_cov) - right_cov - 18.0),
		maxf(120.0, size.y - GameShell.BAR - 64.0)
	)
	var taken: Array[Rect2] = []

	# 1. Peoples' territory names lead at planetary and continental scales.
	if z < 16.0:
		var p_font := ShellTheme.display()
		var p_fs := ShellTheme.px(15 if z < 3.0 else 17)
		var max_peoples := 10 if z < 3.0 else 14
		var p_drawn := 0
		for p in _peoples:
			if p_drawn >= max_peoples:
				break
			var sp := flat_map.project(p["dir"])
			if sp.x < -1e8 or not safe.has_point(sp):
				continue
			var text := String(p["name"]).to_upper()
			var ts := p_font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, p_fs)
			var rect := Rect2(sp - Vector2(ts.x * 0.5, ts.y * 0.5 + 14.0), ts + Vector2(6.0, 4.0))
			if not safe.encloses(rect) or _clashes(rect, taken):
				continue
			var col: Color = (p["colour"] as Color).lightened(0.55)
			_draw_outlined_text(p_font, rect.position + Vector2(3.0, p_font.get_ascent(p_fs) + 1.0), text, p_fs, Color(col, 0.92), 4)
			taken.append(rect.grow(4.0))
			p_drawn += 1

	# 2. Scale-appropriate settlement names (ranked largest first, strict non-overlap).
	var max_places := 8 if z < 2.2 else (14 if z < 8.0 else 20)
	var drawn := 0
	var font := ShellTheme.medium()
	for s in _settlements:
		if drawn >= max_places:
			break
		var nm := String(s["name"])
		if nm == "":
			continue
		var cell := int(s["cell"])
		if z < 2.2 and cell < 4:
			continue
		if z < 6.0 and cell < 3:
			continue
		if z < 14.0 and cell < 2:
			continue
		var sp := flat_map.project(s["dir"])
		if sp.x < -1e8 or not safe.has_point(sp):
			continue
		var fs := ShellTheme.px(15 if cell == 5 else (13 if cell == 4 else (12 if cell == 3 else 11)))
		var text := nm.to_upper() if cell == 5 else nm
		var ts := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs) + Vector2(6.0, 3.0)
		var offsets := [
			Vector2(-ts.x * 0.5, 9.0),
			Vector2(-ts.x * 0.5, -ts.y - 8.0),
			Vector2(10.0, -ts.y * 0.5),
			Vector2(-ts.x - 10.0, -ts.y * 0.5),
		]
		var placed := Rect2()
		for off in offsets:
			var r := Rect2(sp + off, ts)
			if safe.encloses(r) and not _clashes(r, taken):
				placed = r
				break
		if placed.size.x <= 0.0:
			continue
		var tone := Color(0.97, 0.94, 0.84).lerp(SocietyView.people_colour(int(s["people"])).lightened(0.5), 0.22)
		_draw_outlined_text(font, placed.position + Vector2(3.0, font.get_ascent(fs) + 1.0), text, fs, tone, 3)
		taken.append(placed.grow(3.0))
		drawn += 1


static func _clashes(rect: Rect2, taken: Array[Rect2]) -> bool:
	for t in taken:
		if rect.intersects(t):
			return true
	return false


func _draw_outlined_text(font: Font, pos: Vector2, text: String, fs: int, colour: Color, outline_px: int) -> void:
	draw_string_outline(font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, outline_px, INK)
	draw_string(font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, colour)


# Bottom-left dark/gold cartographic bar: calibrated km scale, coordinates & Equal Earth note.
func _draw_cartographic_footer() -> void:
	var r_km := maxf(float(main.state.get("params", {}).get("radius_km", 6371.0)), 1.0)
	var lat := MapProjection.y_to_lat(flat_map.view_y)
	var dx_dlon := MapProjection.dx_dlon_at_y(flat_map.view_y)
	var cos_lat := maxf(cos(lat), 0.15)
	# km per screen pixel along the focal parallel: dlon_per_px * r_km * cos(lat).
	var km_per_px := (r_km * cos_lat) / maxf(flat_map.ppm * dx_dlon, 1e-4)
	var target_km := km_per_px * 110.0
	var nice_steps := [25.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 4000.0, 5000.0, 10000.0]
	var bar_km := 1000.0
	for st in nice_steps:
		if st >= target_km * 0.65:
			bar_km = st
			break
	var bar_px := clampf(bar_km / maxf(km_per_px, 1e-4), 48.0, 150.0)
	var bar_label := "%s km" % Part2Hud.num(bar_km)

	# Show pointer coordinates once the user moves the cursor over the map oval, else focal center.
	var coord_text := MapProjection.format_lat_lon(lat, flat_map.center_lon)
	if _mouse_active:
		var mouse := get_viewport().get_mouse_position()
		var picked := flat_map.pick_detail(mouse)
		if bool(picked["valid"]):
			coord_text = MapProjection.format_lat_lon(float(picked["lat"]), float(picked["lon"]))
	var at_limit := flat_map.zoom_scale >= flat_map.max_scale() * 0.995
	var proj_note := "Equal Earth · %s" % ("Regional limit" if at_limit else "2D Map")
	var font := ShellTheme.medium()
	var fs := ShellTheme.px(ShellTheme.MIN_FONT)
	var coord_w := font.get_string_size(coord_text + "  ·  " + proj_note, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	var bar_w := bar_px + 12.0 + font.get_string_size(bar_label, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	var box_w := maxf(coord_w, bar_w) + 24.0
	var box_h := 46.0
	# Place at bottom-center of the unobstructed strip (clear of NewsFeed on left and drawers on right).
	var left_clear := GameShell.EDGE
	if main.news_feed != null and main.news_feed.visible:
		left_clear = maxf(left_clear, main.news_feed.position.x + main.news_feed.size.x + 16.0)
	var right_clear := size.x - GameShell.EDGE
	if main.ui != null and main.ui.shell != null:
		right_clear -= main.ui.shell.covered()
	var center_x := clampf((size.x - box_w) * 0.5, left_clear, maxf(left_clear, right_clear - box_w))
	var box := Rect2(Vector2(center_x, size.y - GameShell.EDGE - box_h), Vector2(box_w, box_h))
	var border_col := GOLD_BRIGHT.lerp(Color(GOLD, 0.45), 1.0 - _limit_pulse) if _limit_pulse > 0.01 else Color(GOLD, 0.42)
	draw_style_box(UiTheme._box(Color(ShellTheme.SURFACE, 0.92), border_col, 5, 0), box)

	# Top row: scale bar.
	var bx := box.position.x + 12.0
	var by := box.position.y + 14.0
	draw_line(Vector2(bx, by), Vector2(bx + bar_px, by), GOLD_BRIGHT, 1.8, true)
	draw_line(Vector2(bx, by - 4.0), Vector2(bx, by + 3.0), GOLD_BRIGHT, 1.6, true)
	draw_line(Vector2(bx + bar_px * 0.5, by - 2.5), Vector2(bx + bar_px * 0.5, by + 2.0), Color(GOLD, 0.75), 1.2, true)
	draw_line(Vector2(bx + bar_px, by - 4.0), Vector2(bx + bar_px, by + 3.0), GOLD_BRIGHT, 1.6, true)
	draw_string(font, Vector2(bx + bar_px + 10.0, by + 4.0), bar_label, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.TEXT)

	# Bottom row: coordinates + Equal Earth tag (highlighted if at regional zoom limit).
	var cy := box.position.y + 35.0
	draw_string(font, Vector2(bx, cy), coord_text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)
	var sep_x := bx + font.get_string_size(coord_text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	draw_string(font, Vector2(sep_x, cy), "  ·  " + proj_note, HORIZONTAL_ALIGNMENT_LEFT, -1, fs,
		GOLD_BRIGHT if (at_limit or _limit_pulse > 0.05) else Color(GOLD, 0.78))
