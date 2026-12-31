# What the worldbuilder's hand shows on the globe (scripts/world_hand.gd): how
# far the tool in it reaches, the path being drawn, where the riches and the
# climate influences of the open page lie, and beside the pointer what the
# tool is about to do. It draws under every panel.
class_name HandMarks
extends Control

const RING_POINTS := 56
const DARK := Color(0.03, 0.035, 0.05, 0.6)
const RICH := Color(0.99, 0.86, 0.55)
const INFLUENCE := [Color(1.0, 0.55, 0.36), Color(0.52, 0.74, 1.0), Color(0.36, 0.85, 0.80), Color(0.93, 0.78, 0.46)]
const WATER := Color(0.53, 0.88, 1.0)
const TIP_MS := 110

var main: Node
var hand: WorldHand
var tip: PanelContainer
var _tip_words: Label
var _tip_verdict: Label
var _tip_sign: Control
var _tip_no: HBoxContainer
var _tip_ms := 0
var _tip_working := false
var _radius_px := 0.0
var _eye := Vector3.ZERO
var _drew := false


func setup(main_node: Node, in_hand: WorldHand) -> void:
	main = main_node
	hand = in_hand
	hand.changed.connect(func(): _tip_ms = -TIP_MS)
	name = "HandMarks"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	tip = PanelContainer.new()
	tip.theme_type_variation = "TipPanel"
	tip.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(tip)
	var rows := VBoxContainer.new()
	rows.add_theme_constant_override("separation", 3)
	tip.add_child(rows)
	# Why the tool cannot work here: a sign, words and the reason, in red.
	_tip_no = HBoxContainer.new()
	_tip_no.add_theme_constant_override("separation", 6)
	rows.add_child(_tip_no)
	_tip_sign = Control.new()
	_tip_sign.custom_minimum_size = Vector2(16, 16)
	_tip_sign.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_tip_sign.draw.connect(_draw_sign)
	_tip_no.add_child(_tip_sign)
	_tip_verdict = ShellTheme.label("", ShellTheme.SMALL, ShellTheme.LOSS, ShellTheme.medium(), false)
	_tip_no.add_child(_tip_verdict)
	_tip_words = ShellTheme.label("", ShellTheme.SMALL, ShellTheme.TEXT, null, false)
	rows.add_child(_tip_words)
	tip.visible = false


func _process(_delta: float) -> void:
	if main == null or main.rig == null or main.region_view == null:
		return
	var busy: bool = not main.locked() and main.state.get("has_planet", false) and (hand.tool != "" or _placed_shown() or main.ui.shell.showing() == "cell")
	if busy or _drew:
		queue_redraw()
	_drew = busy
	_sync_tip()


# The pages whose placed things stay in sight while they are open.
func _placed_shown() -> bool:
	return main.ui.toolbox.open_page() in ["riches", "climate"]


func _sync_tip() -> void:
	var on: bool = hand.tool != "" and hand.hover != Vector3.ZERO and not main.locked()
	# Keep measured length and the release verdict together as the path crosses 20 km.
	var drawing := hand.working() and hand.tool in WorldHand.PATHS
	if on and (drawing or Time.get_ticks_msec() - _tip_ms > TIP_MS or not tip.visible or _tip_working != hand.working()):
		_tip_ms = Time.get_ticks_msec()
		_tip_working = hand.working()
		hand.seen = hand.look(hand.hover)
		_tip_no.visible = hand.seen["state"] != BrushCheck.OK
		if _tip_no.visible:
			_tip_verdict.text = ("Already so: " if hand.seen["state"] == BrushCheck.ALREADY else "Can't: ") + String(hand.seen["reason"])
			_tip_sign.queue_redraw()
		var words := hand.preview_text(hand.hover)
		var guided: bool = main.ui.shell.guide.visible and not Game.settings.guide_paused \
				and Game.settings.guide_world == 2 and hand.tool == "raise"
		if not guided and not _tip_no.visible and not hand.working() and main.ui.toolbox.open_page() == "":
			var gesture: String = "Drag the land" if hand.tool == "move" else WorldHand.GESTURE_WORDS[WorldHand.gesture(hand.tool)]
			words += ("\n" if words != "" else "") + gesture
		_tip_words.text = hand.use_text() + ("\n" + words if words != "" else "")
		tip.reset_size()
	if not on:
		hand.seen = BrushCheck.ok()
	tip.visible = on
	if not on:
		return
	var p := get_local_mouse_position()
	if main._hover_override != Vector3.ZERO:
		p = main.rig.screen_point(main.rig.surface_at(hand.hover))
	# Leave the footprint clear until it fills the view. The ring itself stays at world scale.
	var angle: float = hand.rings()[0][0] / main.state["params"]["radius_km"]
	var span: float = 2.0 * main.rig.dist * tan(deg_to_rad(main.rig.camera.fov * 0.5))
	_radius_px = angle * size.y / span
	var gap := clampf(_radius_px + 12.0, 26.0, size.y * 0.24)
	var right: float = size.x - main.ui.shell.covered() - tip.size.x - 8.0
	var x := clampf(p.x - tip.size.x * 0.5, 8.0, maxf(8.0, right))
	var y := p.y + gap
	var bottom := size.y - 8.0
	if main.water_preview.on:
		bottom -= main.water_preview.panel_height() + 76.0
	if y + tip.size.y > bottom and p.y - gap - tip.size.y >= GameShell.BAR:
		y = p.y - gap - tip.size.y
	tip.position = Vector2(x, maxf(GameShell.BAR, y)).round()


# Already so: an equals sign in a ring. Cannot: a barred ring.
func _draw_sign() -> void:
	var c := Vector2(8, 8)
	_tip_sign.draw_arc(c, 6.5, 0.0, TAU, 24, ShellTheme.LOSS, 1.8, true)
	if hand.seen["state"] == BrushCheck.ALREADY:
		for y in [-2.2, 2.2]:
			_tip_sign.draw_line(c + Vector2(-3.5, y), c + Vector2(3.5, y), ShellTheme.LOSS, 1.6, true)
	else:
		_tip_sign.draw_line(c + Vector2(-4.6, -4.6), c + Vector2(4.6, 4.6), ShellTheme.LOSS, 1.8, true)


func _draw() -> void:
	if main == null or main.rig == null or main.locked() or not main.state.get("has_planet", false):
		return
	_eye = main.rig.eye()
	match main.ui.toolbox.open_page():
		"riches":
			for e in main.craft.get("endowments", []):
				_ring(e["direction"], e["radius_km"], Color(RICH if e["add"] and e.get("amount", 0.0) >= 0.0 else ShellTheme.LOSS, 0.8), 1.8)
				_name(e["direction"], endowment_name(hand, e))
		"climate":
			for e in main.state.get("shaping", {}).get("influences", []):
				var c: Color = INFLUENCE[int(e["kind"])]
				_ring(e["direction"], e["radius_km"], Color(c, 0.25 + 0.65 * e["share"]), 1.8)
				_name(e["direction"], "%s, %.0f%% left" % [["Warmer", "Cooler", "Wetter", "Drier"][int(e["kind"])], e["share"] * 100.0])
	if main.ui.shell.showing() == "cell" and main.ui.shell.lit().size() > 1:   # where the water of the land being read goes
		_line(SocietyView._chaikin(SocietyView._chaikin(main.ui.shell.lit())), WATER, 2.6)
	if hand.tool == "":
		return
	var pull := hand.points
	match WorldHand.gesture(hand.tool):
		WorldHand.PATH:
			if pull.size() > 0:
				var way := hand.course(hand.hover)
				var half: float = hand.values[WorldHand.options_of(hand.tool)[0]]
				var ink := ShellTheme.ACCENT if hand.seen["state"] == BrushCheck.OK else ShellTheme.LOSS
				_line(_edge(way, half), Color(ink, 0.75), 1.5)
				_line(_edge(way, -half), Color(ink, 0.75), 1.5)
				_line(way, ink, 2.6)
		WorldHand.PULL, WorldHand.AIM:
			if pull.size() == 2:
				var arc := PackedVector3Array()
				for i in 33:
					arc.append(pull[0].slerp(pull[1], i / 32.0))
				if hand.tool == "impact":
					arc.reverse()   # it flies the way the pointer went, and strikes where it began
				_line(arc, ShellTheme.ACCENT, 2.6)
				if hand.tool in ["push", "impact"]:
					_head(pull[0], pull[1])
	# The nearest ring is the globe's own (Globe.set_cursor); the others are drawn here.
	var at := pull[0] if hand.working() and pull.size() > 0 and WorldHand.gesture(hand.tool) == WorldHand.AIM else hand.hover
	if at != Vector3.ZERO:
		# A locator, separate from the true ring, for subpixel or off-screen edges.
		if _radius_px < 9.0 or _radius_px > size.y * 0.45 or hand.working() or absf(at.y) > 0.95:
			var centre: Vector2 = main.rig.screen_point(main.rig.surface_at(at))
			var ink := ShellTheme.ACCENT if hand.seen["state"] == BrushCheck.OK else ShellTheme.LOSS
			for axis in [Vector2.LEFT, Vector2.RIGHT, Vector2.UP, Vector2.DOWN]:
				draw_line(centre + axis * 6.0, centre + axis * 13.0, DARK, 4.0, true)
				draw_line(centre + axis * 6.0, centre + axis * 13.0, ink, 2.0, true)
		var all := hand.rings()
		for i in range(1, all.size()):
			var colour: Color = Color.WHITE if hand.seen["state"] == BrushCheck.OK else ShellTheme.LOSS
			_ring(at, all[i][0], Color(colour, all[i][1]), 1.4)


static func endowment_name(from: WorldHand, e: Dictionary) -> String:
	var what := "Riches"
	match int(e["kind"]):
		1:
			for m in from.minerals:
				if int(m["good"]) == int(e["good"]):
					what = String(m["name"]).capitalize()
		2:
			what = "Salt"
		4:
			for w in from.wild_kinds:
				if int(w["good"]) == int(e["good"]):
					what = String(w["wild"]).capitalize()
		6:
			return "Soil %+.0f%%" % (float(e["amount"]) * 100.0)
	return what if e["add"] else "No " + what.to_lower()


# --- Drawing on the ground ----------------------------------------------------------------

func _ring(at: Vector3, km: float, c: Color, width: float) -> void:
	var angle := km / float(main.state["params"]["radius_km"])
	if angle <= 0.0 or angle > PI * 0.95:
		return
	var a := at.cross(Vector3.UP if absf(at.y) < 0.95 else Vector3.RIGHT).normalized()
	var b := at.cross(a)
	var round_it := PackedVector3Array()
	for i in RING_POINTS + 1:
		var t := TAU * i / RING_POINTS
		round_it.append(at * cos(angle) + (a * cos(t) + b * sin(t)) * sin(angle))
	_line(round_it, c, width)


# A line over the ground, without the parts that lie beyond the horizon.
func _line(way: PackedVector3Array, c: Color, width: float) -> void:
	if way.size() < 2:
		return
	var rv: RegionView = main.region_view
	var on: PackedVector3Array = main.sim.surface_points(rv.center, rv.radius_km, way, main.globe.exaggeration_now, false)
	var run := PackedVector2Array()
	for p in on:
		if (_eye - p).dot(p) > 0.0 and not main.rig.behind(p):
			run.append(main.rig.screen_point(p))
			continue
		_stroke(run, c, width)
		run = PackedVector2Array()
	_stroke(run, c, width)


func _stroke(run: PackedVector2Array, c: Color, width: float) -> void:
	if run.size() < 2:
		return
	draw_polyline(run, Color(DARK, DARK.a * c.a), width + 2.6, true)
	draw_polyline(run, c, width, true)


# The path carried `km` to its side.
func _edge(way: PackedVector3Array, km: float) -> PackedVector3Array:
	var out := PackedVector3Array()
	var off := km / float(main.state["params"]["radius_km"])
	for i in way.size():
		var along := way[mini(i + 1, way.size() - 1)] - way[maxi(i - 1, 0)]
		var side := way[i].cross(along)
		out.append((way[i] + (side.normalized() * off if side.length() > 1e-9 else Vector3.ZERO)).normalized())
	return out


func _head(from: Vector3, to: Vector3) -> void:
	var a: Vector3 = main.rig.surface_at(from.slerp(to, 0.94))
	var b: Vector3 = main.rig.surface_at(to)
	if (_eye - b).dot(b) <= 0.0 or main.rig.behind(b):
		return
	var tip_at: Vector2 = main.rig.screen_point(b)
	var d: Vector2 = (tip_at - main.rig.screen_point(a)).normalized()
	if d == Vector2.ZERO:
		return
	var s := d.orthogonal()
	draw_colored_polygon(PackedVector2Array([tip_at + d * 11.0, tip_at - d * 6.0 + s * 8.0, tip_at - d * 6.0 - s * 8.0]), ShellTheme.ACCENT)


func _name(at: Vector3, words: String) -> void:
	var p: Vector3 = main.rig.surface_at(at)
	if (_eye - p).dot(p) <= 0.0 or main.rig.behind(p):
		return
	var q: Vector2 = main.rig.screen_point(p)
	var face := ShellTheme.medium()
	var w := face.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.SMALL).x
	draw_string_outline(face, q + Vector2(-w * 0.5, 5.0), words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.SMALL, 5, Color(0, 0, 0, 0.75))
	draw_string(face, q + Vector2(-w * 0.5, 5.0), words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.SMALL, ShellTheme.TEXT)
