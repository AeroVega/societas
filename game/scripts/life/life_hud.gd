# What the age of life says and asks, over the picture: which age this is, one line about what is
# seen there or why it happened, and the thread of chapters lived through. The name comes when the
# camera has arrived and goes when it leaves. The line stays in one place, and each one is left up
# for as long as it takes to read before the next may take its place.
class_name LifeHud
extends Control

const NAMES := ["The world we made", "First life", "A changing air", "Ashore", "A world takes root", "A hard age", "The first people"]
const READ_S := 1.2             # to find a line
const WORD_S := 0.33            # and then for each word of it (about 180 a minute)
const LEAST_S := 3.0

var journey: LifeJourney
var main: Node
var _veil: ColorRect
var _shade: TextureRect       # behind the words
var _words: VBoxContainer
var _head: VBoxContainer       # the chapter's age, name and place
var _age: Label
var _title: Label
var _where: Label
var _cause: Label
var _track: Control
var _track_plate: PanelContainer
var _clock: Label
var _chapter_label: Label
var _controls: HBoxContainer
var _pause: Button
var _faster: Button
var _next: Button
var _skip: Button
var _menu: Button
var _jumping: CenterContainer
var _jumping_status: Label
var _jumping_bar: ProgressBar
var _card: PanelContainer
var _card_box: VBoxContainer
var _shown_words := false
var _told := {}               # the chapter the words are about
var _words_a := 0.0
var _wanted := ""             # the line the picture asks for
var _line_a := 0.0
var _read_s := 0.0             # how long the line shown has been up
var _aside := false            # the words have been read, and the land is seen without them
var _aside_a := 1.0
var _hot := -1               # the chapter on the thread under the pointer


func setup(owner_journey: LifeJourney) -> void:
	journey = owner_journey
	main = journey.main
	theme = OpeningLook.theme()
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visible = false
	_veil = ColorRect.new()
	_veil.color = Color.BLACK
	_veil.modulate.a = 0.0
	_veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_veil.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(_veil)
	_shade = _dusk(0.0)
	add_child(_shade)

	_words = VBoxContainer.new()
	_words.add_theme_constant_override("separation", 16)
	_words.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_words)
	_words.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
	_words.offset_left = 72
	_words.offset_right = 792
	_words.offset_bottom = -96
	_words.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_head = VBoxContainer.new()
	_head.add_theme_constant_override("separation", 6)
	_head.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_head.modulate.a = 0.0
	_words.add_child(_head)
	_age = _line(20, OpeningLook.GOLD, OpeningLook.serif(20, 0.10, 500))
	_title = _line(50, OpeningLook.IVORY, OpeningLook.serif(50, 0.01, 440))
	_where = _line(18, OpeningLook.DIM, ShellTheme.medium())
	_cause = _line(19, OpeningLook.IVORY, ShellTheme.regular())
	for l: Label in [_age, _title, _where, _cause]:
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		(_words if l == _cause else _head).add_child(l)
	# Room for three lines, so that nothing above moves when one line takes another's place.
	_cause.custom_minimum_size.y = 3.0 * _cause.get_line_height()
	_cause.modulate.a = 0.0

	_track_plate = PanelContainer.new()
	_track_plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_track_plate.add_theme_stylebox_override("panel", UiTheme._box(Color(OpeningLook.CHARCOAL, 0.78), Color(OpeningLook.GOLD, 0.24), 8, 8))
	add_child(_track_plate)
	_track_plate.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM)
	_track_plate.offset_left = -300
	_track_plate.offset_right = 300
	_track_plate.offset_top = -102
	_track_plate.offset_bottom = -14
	var tcol := VBoxContainer.new()
	tcol.add_theme_constant_override("separation", 2)
	tcol.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_track_plate.add_child(tcol)
	var trow := HBoxContainer.new()
	trow.alignment = BoxContainer.ALIGNMENT_CENTER
	trow.add_theme_constant_override("separation", 12)
	trow.mouse_filter = Control.MOUSE_FILTER_IGNORE
	tcol.add_child(trow)
	_chapter_label = _line(ShellTheme.SMALL, OpeningLook.GOLD, ShellTheme.medium())
	trow.add_child(_chapter_label)
	_clock = _line(ShellTheme.BODY, OpeningLook.IVORY, OpeningLook.serif(ShellTheme.BODY, 0.04, 460))
	_clock.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	trow.add_child(_clock)
	_track = Control.new()
	_track.custom_minimum_size = Vector2(560, 44)
	_track.mouse_filter = Control.MOUSE_FILTER_STOP
	_track.draw.connect(_draw_track)
	_track.gui_input.connect(_on_track)
	_track.mouse_exited.connect(func():
		_hot = -1
		_track.queue_redraw())
	tcol.add_child(_track)

	_controls = HBoxContainer.new()
	_controls.add_theme_constant_override("separation", 8)
	_controls.alignment = BoxContainer.ALIGNMENT_END
	add_child(_controls)
	_controls.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_RIGHT, Control.PRESET_MODE_MINSIZE, 24)
	_controls.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_controls.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_pause = _pill("Pause ({pause})", func(): journey.toggle_pause(), _controls, false)
	_faster = _pill("Faster · 3× ({speed_up})", func(): journey.set_fast(not journey.fast), _controls, false)
	_next = _pill("Next chapter", func(): journey.skip(), _controls, false)
	_next.tooltip_text = "Jump straight to the next milestone in the age of life."
	_skip = _pill("Skip to first people ({cancel})", func(): journey.skip_all(), _controls, true)
	_skip.tooltip_text = "End the whole age sequence and go straight to the first people."
	_menu = _pill("Menu ({cancel})", func(): main.pause_menu.open(), _controls, false)
	_menu.visible = false

	_card = PanelContainer.new()
	add_child(_card)
	_card.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
	_card.offset_left = 72
	_card.offset_right = 652
	_card.offset_bottom = -110
	_card.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_card.visible = false
	_card_box = VBoxContainer.new()
	_card_box.add_theme_constant_override("separation", 8)
	_card.add_child(_card_box)

	# Shown cleanly over the dark veil while "Straight to the first people" simulates the remaining ages.
	_jumping = CenterContainer.new()
	_jumping.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_jumping.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_jumping.visible = false
	add_child(_jumping)
	var jpanel := PanelContainer.new()
	jpanel.add_theme_stylebox_override("panel", UiTheme._box(Color(OpeningLook.CHARCOAL, 0.96), Color(OpeningLook.GOLD, 0.35), 10, 26))
	jpanel.custom_minimum_size.x = 500
	_jumping.add_child(jpanel)
	var jcol := VBoxContainer.new()
	jcol.add_theme_constant_override("separation", 12)
	jpanel.add_child(jcol)
	var jtitle := _line(ShellTheme.TITLE - 2, OpeningLook.GOLD, OpeningLook.serif(ShellTheme.TITLE - 2, 0.02, 480))
	jtitle.text = "Advancing to the first people"
	jtitle.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	jcol.add_child(jtitle)
	_jumping_status = _line(ShellTheme.BODY, OpeningLook.IVORY, ShellTheme.regular())
	_jumping_status.text = "Living through the remaining ages — your planet's history still unfolds in full."
	_jumping_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_jumping_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	jcol.add_child(_jumping_status)
	_jumping_bar = ProgressBar.new()
	_jumping_bar.show_percentage = false
	_jumping_bar.min_value = 0.0
	_jumping_bar.max_value = 1.0
	_jumping_bar.custom_minimum_size = Vector2(420, 8)
	_jumping_bar.add_theme_stylebox_override("fill", UiTheme._box(OpeningLook.GOLD, Color(0, 0, 0, 0), 4, 0))
	jcol.add_child(_jumping_bar)


# Darkness gathered in a corner of the picture (0 the left, 1 the right), for words to stand on. The rest of
# the picture is left alone.
static func _dusk(side: float) -> TextureRect:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 0.35, 0.70, 1.0])
	g.colors = PackedColorArray([0.74, 0.54, 0.17, 0.0].map(func(a: float) -> Color: return Color(0.006, 0.008, 0.012, a)))
	var tex := GradientTexture2D.new()
	tex.gradient = g
	tex.width = 256
	tex.height = 256
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(side, 1.0)
	tex.fill_to = Vector2(1.0 - side, 1.0)
	var r := TextureRect.new()
	r.texture = tex
	r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	r.stretch_mode = TextureRect.STRETCH_SCALE
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	r.set_anchors_preset(Control.PRESET_FULL_RECT)
	r.anchor_left = 0.42 * side
	r.anchor_right = 0.58 + 0.42 * side
	r.anchor_top = 0.46
	r.modulate.a = 0.0
	return r


static func _line(size: int, colour: Color, face: Font) -> Label:
	var l := Label.new()
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	l.add_theme_font_override("font", face)
	ShellTheme.set_font_size(l, size)
	l.add_theme_color_override("font_color", colour)
	l.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.72))
	l.add_theme_constant_override("shadow_offset_x", 0)
	l.add_theme_constant_override("shadow_offset_y", 1)
	l.add_theme_constant_override("shadow_outline_size", 6)
	return l


static func _pill(text: String, callback: Callable, into: Control, prominent: bool) -> Button:
	var b := Button.new()
	b.text = Controls.text(text)
	b.set_meta("words", text)
	b.pressed.connect(callback)
	b.focus_mode = Control.FOCUS_ALL
	ShellTheme.set_font_size(b, ShellTheme.BODY)
	b.add_theme_font_override("font", ShellTheme.bold() if prominent else ShellTheme.medium())
	b.custom_minimum_size = Vector2(150 if prominent else 0, 42 if prominent else 38)
	var bg := UiTheme._box(Color(OpeningLook.CHARCOAL, 0.90 if prominent else 0.84),
		Color(OpeningLook.GOLD, 0.62 if prominent else 0.30), 6, 8)
	bg.content_margin_left = 16
	bg.content_margin_right = 16
	var hov := bg.duplicate()
	hov.bg_color = Color(OpeningLook.CHARCOAL, 0.98)
	hov.border_color = OpeningLook.GOLD
	b.add_theme_stylebox_override("normal", bg)
	b.add_theme_stylebox_override("hover", hov)
	b.add_theme_stylebox_override("pressed", hov)
	b.add_theme_color_override("font_color", OpeningLook.GOLD if prominent else OpeningLook.IVORY)
	b.add_theme_color_override("font_hover_color", OpeningLook.GOLD)
	into.add_child(b)
	return b


static func _quiet(text: String, callback: Callable, into: Control) -> Button:
	var b := Button.new()
	b.theme_type_variation = "QuietButton"
	b.text = Controls.text(text)
	b.set_meta("words", text)
	b.pressed.connect(callback)
	b.focus_mode = Control.FOCUS_ALL
	into.add_child(b)
	return b


# --- When it shows what ------------------------------------------------------------------------

func open() -> void:
	visible = true
	hush()
	_card.visible = false
	_jumping.visible = false
	for c: Control in [_track_plate, _track, _clock, _controls]:
		c.visible = true
	modulate.a = 1.0


func close() -> void:
	visible = false
	_card.visible = false
	_jumping.visible = false
	_say_words(false)
	_words_a = 0.0
	hush()


func going_to_people() -> void:
	visible = true
	_say_words(false)
	_words_a = 0.0
	hush()
	_words.visible = false
	_shade.modulate.a = 0.0
	_track_plate.visible = false
	_controls.visible = false
	_card.visible = false
	_jumping.visible = true
	_jumping.move_to_front()


func veil(a: float) -> void:
	_veil.modulate.a = a


# The ages are being worked out: the camera has not left yet.
func waiting() -> void:
	open()
	_track.visible = false
	_controls.visible = false
	_chapter_label.text = ""
	_clock.text = "The ages gather…"


func flying() -> void:
	_say_words(false)
	hush()
	_jumping.visible = false
	_track_plate.visible = true
	_track.visible = true
	_controls.visible = true
	_next.visible = true
	_track.queue_redraw()


# The camera has come to where it happened: what it was, where and why.
func arrived(yes: bool) -> void:
	var c := journey.chapter_now()
	if yes and (not _shown_words or c != _told):
		_told = c
		_title.text = c["title"]
		_where.text = Game.sentence(String(c["where"]))
	_say_words(yes)


# Words about the world on the way to a chapter, that belong to none.
func passing(yes: bool, title: String, says: String) -> void:
	if yes and not _shown_words:
		_told = {}
		_title.text = title
		_where.text = ""
	_say_words(yes)
	say(says if yes else "")


func _say_words(yes: bool) -> void:
	_shown_words = yes


# The line to show: it comes once the one before it has been read.
func say(text: String) -> void:
	_wanted = text


# Whether the line that is wanted is up and has been up long enough to read.
func read() -> bool:
	return _cause.text == _wanted and (_wanted == "" or _read_s >= read_time(_wanted))


static func read_time(text: String) -> float:
	return maxf(LEAST_S, READ_S + WORD_S * text.split(" ", false).size())


# The picture is cut: what was said of the one before is not carried over.
func hush() -> void:
	_wanted = ""
	_cause.text = ""
	_line_a = 0.0
	_cause.modulate.a = 0.0
	_aside = false
	_aside_a = 1.0


func looking(yes: bool) -> void:
	_aside = yes


# A choice nature leaves open before the first camps (the refuge, the herd, the crossing):
# `options` are [label, tooltip, callback]; the last way is always to leave it alone.
func ask(age: String, title: String, text: String, options: Array, leave: Callable) -> void:
	ShellTheme.empty(_card_box)
	_card_box.add_child(_wrapped(_line(17, OpeningLook.GOLD, OpeningLook.serif(17, 0.08, 480)), age))
	_card_box.add_child(_wrapped(_line(30, OpeningLook.IVORY, OpeningLook.serif(30, 0.01, 440)), title))
	_card_box.add_child(_wrapped(_line(17, OpeningLook.IVORY, ShellTheme.regular()), text))
	var row := HFlowContainer.new()
	row.add_theme_constant_override("h_separation", 8)
	row.add_theme_constant_override("v_separation", 8)
	_card_box.add_child(row)
	for o in options:
		var b := ShellTheme.button(o[0], o[2])
		b.tooltip_text = o[1]
		row.add_child(b)
	_quiet("Leave it alone ({pause})", leave, row)
	_say_words(false)
	_track_plate.visible = false
	_track.visible = false
	_clock.visible = false
	_controls.visible = false
	UiMotion.reveal(_card, Vector2(0.0, 1.0))


func close_card() -> void:
	if _card.visible:
		UiMotion.conceal(_card, Vector2(0.0, 1.0))


func asking() -> bool:
	return UiMotion.is_shown(_card)


static func _wrapped(l: Label, text: String) -> Label:
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	return l


# --- Every frame ---------------------------------------------------------------------------------

var _track_sig := ""


func sync() -> void:
	if not visible:
		return
	if _jumping.visible:
		var total := maxi(journey.chapters.size(), 1)
		var st := clampi(journey.stage_now() + 1, 1, total)
		var pulse := 0.08 * (0.5 + 0.5 * sin(Time.get_ticks_msec() * 0.004))
		_jumping_bar.value = clampf(float(st) / float(total) * 0.88 + pulse, 0.05, 0.98)
		_jumping_status.text = "Living through the ages (chapter %d of %d) — your planet's history unfolds in full." % [st, total]
		return
	var delta := get_process_delta_time()
	var want := 1.0 if _shown_words else 0.0
	var step := delta / (0.25 if UiMotion.reduced() else (0.9 if want > _words_a else 0.35))
	_words_a = move_toward(_words_a, want, step)
	_head.modulate.a = smoothstep(0.0, 1.0, _words_a)
	# The line under it: the old one goes once it has been read, then the new one comes.
	var due: bool = _cause.text != _wanted and (_cause.text == "" or _read_s >= read_time(_cause.text))
	_line_a = move_toward(_line_a, 0.0 if due or _cause.text == "" else 1.0, delta / (0.2 if UiMotion.reduced() else 0.45))
	if due and _line_a <= 0.0:
		_cause.text = _wanted
		_read_s = 0.0
	elif _line_a > 0.5 and not journey.paused:
		_read_s += delta
	_cause.modulate.a = smoothstep(0.0, 1.0, _line_a)
	_aside_a = move_toward(_aside_a, 0.0 if _aside else 1.0, delta / (0.25 if UiMotion.reduced() else 0.9))
	_words.modulate.a = _aside_a
	_words.visible = maxf(_words_a, _line_a) > 0.0
	_shade.modulate.a = maxf(_head.modulate.a, _cause.modulate.a) * _aside_a
	if journey.chapters.is_empty():
		return
	var end := journey.end_myr()
	var age_str := ago(end - float(journey.chapter_now().get("years", 0.0)) / 1e6) if journey.at >= 0 else ""
	if _age.text != age_str:
		_age.text = age_str
	var ch_idx := clampi(journey.at + 1, 1, journey.chapters.size())
	_chapter_label.text = "Chapter %d of %d" % [ch_idx, journey.chapters.size()]
	if journey.mode != LifeJourney.WAITING:
		var clk_str := ago(end - journey.myr)
		if journey.paused:
			clk_str += "  ·  Paused"
		elif journey.fast:
			clk_str += "  ·  3×"
		if _clock.text != clk_str:
			_clock.text = clk_str
	_clock.visible = journey.mode in [LifeJourney.ROUND, LifeJourney.DOWN]
	_pause.text = Controls.text("Continue ({pause})" if journey.paused else "Pause ({pause})")
	var ending := "End replay" if journey.replaying else "Skip to first people"
	_skip.text = ending if journey.paused else Controls.text(ending + " ({cancel})")
	_menu.visible = journey.paused
	_faster.text = Controls.text("3× · Slower ({speed_down})" if journey.fast else "Faster · 3× ({speed_up})")
	_faster.add_theme_color_override("font_color", OpeningLook.GOLD if journey.fast else OpeningLook.IVORY)
	var track_sig := "%d|%d|%d|%d|%d|%d" % [int(journey.myr * 10.0), journey.at, journey.stage_now(), journey.mode, _hot, hash(journey.chapters)]
	if track_sig != _track_sig:
		_track_sig = track_sig
		_track.queue_redraw()


# How long before the first people, in words: their time is where the story is told from.
static func ago(myr_before: float) -> String:
	var y := maxf(myr_before, 0.0)
	if y >= 1000.0:
		return "%.2f billion years ago" % (y / 1000.0)
	if y >= 0.05:
		return "%d million years ago" % maxi(roundi(y), 1)
	return "The time of the first people"


# --- The thread of chapters --------------------------------------------------------------------------

func _track_x(myr: float) -> float:
	var a := float(journey.chapters[0]["years"]) / 1e6
	return 10.0 + (_track.size.x - 20.0) * clampf((myr - a) / maxf(journey.end_myr() - a, 1.0), 0.0, 1.0)


func _draw_track() -> void:
	if journey.chapters.is_empty() or _track.size.x < 40.0:
		return
	var y := 16.0
	_track.draw_line(Vector2(10, y), Vector2(_track.size.x - 10.0, y), Color(OpeningLook.IVORY, 0.22), 1.5, true)
	var here := _track_x(journey.myr)
	_track.draw_line(Vector2(10, y), Vector2(here, y), Color(OpeningLook.GOLD, 0.85), 2.0, true)
	var seen := maxi(journey.stage_now(), journey.at)
	for i in journey.chapters.size():
		var x := _track_x(float(journey.chapters[i]["years"]) / 1e6)
		var done := i <= seen
		# What is still to come has no name yet.
		var c := OpeningLook.GOLD if done else Color(OpeningLook.IVORY, 0.35)
		_track.draw_circle(Vector2(x, y), 5.0 if i == journey.at else 3.4, Color(0.02, 0.02, 0.03, 0.9))
		_track.draw_circle(Vector2(x, y), 4.0 if i == journey.at else 2.6, c)
	_track.draw_circle(Vector2(here, y), 2.2, OpeningLook.IVORY)
	if _hot >= 0 and _hot <= seen:
		var face := ShellTheme.medium()
		var fs := ShellTheme.px(ShellTheme.MIN_FONT)
		var words: String = NAMES[int(journey.chapters[_hot]["kind"])]
		var w := face.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		var x := clampf(_track_x(float(journey.chapters[_hot]["years"]) / 1e6) - w * 0.5, 2.0, _track.size.x - w - 2.0)
		_track.draw_string(face, Vector2(x, y + 24.0), words, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, OpeningLook.IVORY)


# Click a chapter lived through to see it again.
func _on_track(event: InputEvent) -> void:
	if journey.chapters.is_empty() or not event is InputEventMouse:
		return
	var near := -1
	for i in journey.chapters.size():
		if absf(_track_x(float(journey.chapters[i]["years"]) / 1e6) - (event as InputEventMouse).position.x) < 11.0:
			near = i
	if near != _hot:
		_hot = near
		_track.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND if near >= 0 and near <= journey.stage_now() and journey.mode == LifeJourney.REST else Control.CURSOR_ARROW
		_track.queue_redraw()
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT and near >= 0 and journey.mode == LifeJourney.REST:
		journey.replay(near)
