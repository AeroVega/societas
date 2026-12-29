# The formation of the player's planet, from the confirmed settings to the first look at the
# world: the field's debris falls together, ever larger bodies strike, the last one melts it
# through, and as the magma cools the planet the player asked for lies under it, already the
# real one (the main scene's globe). It ends where the main scene's camera stands, so nothing
# jumps when the controls appear.
#
# The film is direction only. The simulation makes the planet while it plays and then holds it
# at its first moment (WorldConfig::hold), so a watched and a skipped film hand over the same
# world, tick for tick. Every picture is a function of `t`; if the planet is not ready when the
# last great impact is due, the film stays in the gathering before it (HOLD_AT) until it is.
class_name FormationFilm
extends CanvasLayer

signal finished

const FIRST := 10.0          # the three impacts, seconds in
const SECOND := 15.6
const GIANT := 22.6
const TAKEOVER := GIANT + 0.32   # under its flash, the real globe takes the body's place
const BARE_FROM := 27.6      # the crust founders and clears off the planet's own ground
const BARE_TO := 35.2
const SWING_FROM := 26.4     # the camera goes round to the lit side
const END := 38.5
const APPROACH := 4.8        # how long each great body is seen coming
const HOLD_AT := GIANT - APPROACH - 0.4
const GIVE_UP := 60.0       # seconds to wait for a planet that never comes
const VIEW_DIST := 2.2       # the main scene's opening distance (CameraRig.dist)
const VIEW_LAT := 0.24       # and how the planet is first seen: a little north,
const VIEW_FROM_SUN := 0.92  # the star over the shoulder, night along one edge
const FADE := 0.7            # a skip's and reduced motion's crossfades
const STRIKE_EVERY := 0.62   # the smaller falls between the great ones

# How each great body comes in: seen from the camera at its impact, across and up the face, and
# how large it is.
const GREAT := [
	{"at": FIRST, "across": 0.62, "up": 0.25, "size": 0.16, "heat": 1.1, "wide": 0.42, "burst": 0.62},
	{"at": SECOND, "across": -0.75, "up": 0.10, "size": 0.27, "heat": 1.3, "wide": 0.50, "burst": 1.05},
	{"at": GIANT, "across": 0.55, "up": -0.22, "size": 0.50, "heat": 2.4, "wide": 0.95, "burst": 2.3},
]

var t := 0.0
var playing := true
var skipped := false
var main: Node3D
var reduced := false
var stage: Primordial

var _waiting_from := -1       # when the wait for the planet began, by the real clock (ms)
var _lava := 0.0
var _from: Transform3D
var _ends: Transform3D         # the main camera's place, in the field's axes
var _aimed := false            # the planet's sun is known and the stage stands in its frame
var _taken := false            # the globe has taken the body's place
var _globe_lava: ShaderMaterial
var _strikes := PackedVector4Array()
var _heats := PackedVector4Array()
var _dirs := []                # where each great body strikes, in the field's axes
var _skip: Button
var _progress_box: PanelContainer
var _progress_label: Label
var _progress_bar: ProgressBar
var _veil: ColorRect
var _fade := 0.0               # 0 nothing, above 0 a dip to dark under way
var _dip := 0                  # 1 going dark, -1 coming back
var _said := {}                # the sound cues given


func _ready() -> void:
	name = "FormationFilm"
	layer = 90
	reduced = UiMotion.reduced()
	stage = Primordial.ensure()
	_from = stage.pose_now()
	stage.filming = true
	stage.clashes = false
	stage.field("film_from", stage.drift_time)
	_strikes.resize(6)
	_heats.resize(6)
	for g in GREAT:
		_dirs.append(_strike_dir(g))
	var root := Control.new()
	root.theme = OpeningLook.theme()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(root)
	_veil = ColorRect.new()
	_veil.color = Color.BLACK
	_veil.modulate.a = 0.0
	_veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_veil.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.add_child(_veil)
	_skip = Button.new()
	_skip.text = Controls.text("Skip ({cancel})")
	_skip.focus_mode = Control.FOCUS_NONE
	_skip.custom_minimum_size = Vector2(154, 44)
	ShellTheme.set_font_size(_skip, ShellTheme.BODY)
	_skip.add_theme_font_override("font", ShellTheme.medium())
	_skip.add_theme_color_override("font_color", OpeningLook.IVORY)
	_skip.add_theme_color_override("font_hover_color", OpeningLook.GOLD)
	var skip_box := UiTheme._box(Color(OpeningLook.CHARCOAL, 0.88), Color(OpeningLook.GOLD, 0.48), 6, 8)
	skip_box.content_margin_left = 18
	skip_box.content_margin_right = 18
	var skip_hover := skip_box.duplicate()
	skip_hover.bg_color = Color(OpeningLook.CHARCOAL, 0.96)
	skip_hover.border_color = OpeningLook.GOLD
	_skip.add_theme_stylebox_override("normal", skip_box)
	_skip.add_theme_stylebox_override("hover", skip_hover)
	_skip.add_theme_stylebox_override("pressed", skip_hover)
	_skip.modulate.a = 0.0
	_skip.pressed.connect(skip)
	root.add_child(_skip)
	_skip.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_RIGHT, Control.PRESET_MODE_MINSIZE, 28)

	_progress_box = PanelContainer.new()
	_progress_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_progress_box.add_theme_stylebox_override("panel", UiTheme._box(Color(OpeningLook.CHARCOAL, 0.84), Color(OpeningLook.GOLD, 0.28), 6, 10))
	var pcol := VBoxContainer.new()
	pcol.add_theme_constant_override("separation", 6)
	pcol.custom_minimum_size.x = 300
	_progress_box.add_child(pcol)
	_progress_label = Label.new()
	_progress_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	ShellTheme.set_font_size(_progress_label, ShellTheme.SMALL)
	_progress_label.add_theme_color_override("font_color", OpeningLook.IVORY)
	pcol.add_child(_progress_label)
	_progress_bar = ProgressBar.new()
	_progress_bar.show_percentage = false
	_progress_bar.min_value = 0.0
	_progress_bar.max_value = 1.0
	_progress_bar.custom_minimum_size = Vector2(280, 6)
	_progress_bar.add_theme_stylebox_override("fill", UiTheme._box(OpeningLook.GOLD, Color(0, 0, 0, 0), 3, 0))
	pcol.add_child(_progress_bar)
	_progress_box.modulate.a = 0.0
	root.add_child(_progress_box)
	_progress_box.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 28)

	create_tween().tween_property(_skip, "modulate:a", 0.96, 0.7).set_delay(0.8)
	create_tween().tween_property(_progress_box, "modulate:a", 0.92, 0.7).set_delay(0.8)
	if reduced or not Game.settings.formation_film:
		skip()


# The new-game sheet, taken from its scene (which goes at once) and faded out here.
func see_off(sheet: Control) -> void:
	var at := sheet.get_global_rect()
	sheet.reparent(_veil.get_parent(), false)
	sheet.theme = OpeningLook.theme()
	sheet.position = at.position
	sheet.size = at.size
	sheet.process_mode = Node.PROCESS_MODE_DISABLED
	_veil.get_parent().move_child(sheet, 0)
	var tween := create_tween()
	tween.tween_property(sheet, "modulate:a", 0.0, 0.5)
	tween.tween_callback(sheet.queue_free)


# The main scene is built (it calls this last in its _ready).
func attach(scene: Node3D) -> void:
	main = scene
	# Input reaches the last node of the tree first: the film's before the scene's behind it.
	get_tree().root.move_child(self, -1)


func skip() -> void:
	if skipped:
		return
	skipped = true
	_skip.visible = false
	if _progress_box != null:
		_progress_label.text = "Finishing planet setup…"
		_progress_bar.value = 1.0
	_say("skip")


func _input(event: InputEvent) -> void:
	if not playing or event is InputEventMouse:
		return  # the pointer reaches only the film's own controls: they cover the screen
	if Controls.pressed(event, "cancel") or event.is_action_pressed("ui_cancel"):
		skip()
	get_viewport().set_input_as_handled()


# Putting the new planet on the globe takes the main scene about a fifth of a second. While the
# film plays it waits for the flash of an impact, where a held picture is part of the blow.
func wants_quiet() -> bool:
	if skipped or t > SECOND + 0.04:
		return false
	return t < FIRST + 0.04 or t > FIRST + 0.5


# The planet is made, on the globe and in its sky, and the interface has read it.
func _planet_ready() -> bool:
	return main != null and is_instance_valid(main) and main.planet_shown()


func _process(delta: float) -> void:
	if not playing:
		return
	delta = minf(delta, 0.1)   # a slow frame while the scene behind loads holds the film, it does not jump it
	_lava += delta
	var ready := _planet_ready()
	if ready and not _aimed:
		_aim()
	if skipped:
		_cut_short(delta, ready)
	else:
		var next := t + delta
		if next >= HOLD_AT and t < HOLD_AT + 0.001 and not ready:
			next = HOLD_AT
			_wait()
		t = next
		if t >= TAKEOVER and not _taken:
			_take_over()
	if not ready and _waiting_from >= 0 and Time.get_ticks_msec() - _waiting_from > GIVE_UP * 1000.0:
		push_error("The planet was not made in %d seconds: showing the main scene as it is." % int(GIVE_UP))
		_finish()
		return
	if _progress_box != null and not skipped:
		var share := clampf(t / END, 0.0, 1.0)
		_progress_bar.value = share
		var rem := maxi(ceili(END - t), 1)
		if t >= HOLD_AT - 0.01 and not ready:
			_progress_label.text = "Shaping terrain and climate…"
		elif t < FIRST:
			_progress_label.text = "Gathering planetesimals  ·  %d s left" % rem
		elif t < GIANT:
			_progress_label.text = "Accretion and impacts  ·  %d s left" % rem
		elif t < BARE_FROM:
			_progress_label.text = "Molten world  ·  %d s left" % rem
		else:
			_progress_label.text = "Cooling crust and sky  ·  %d s left" % rem
	_show(t)
	if t >= END and _dip == 0:
		_finish()


# By the real clock: how long a planet takes has nothing to do with how fast the film runs.
func _wait() -> void:
	if _waiting_from < 0:
		_waiting_from = Time.get_ticks_msec()


# A skip (and reduced motion): dim, wait for the planet if it is still being made, and open on
# the film's last picture.
func _cut_short(delta: float, ready: bool) -> void:
	if _dip == 0 and t < END:
		_dip = 1
	if _dip == 1:
		_fade = minf(_fade + delta / FADE, 1.0)
		if not reduced and t < HOLD_AT:
			t += delta
		if _fade >= 1.0:
			_wait()
			if ready:
				t = END
				_take_over()
				_dip = -1
	elif _dip == -1:
		_fade = maxf(_fade - delta / FADE, 0.0)
		if _fade <= 0.0:
			_dip = 0
	_veil.modulate.a = smoothstep(0.0, 1.0, _fade)


# The real planet is known: turn the whole stage into its frame (the picture stays as it is) and
# set the main camera where the film will end.
func _aim() -> void:
	_aimed = true
	var orbit: Dictionary = main.state.get("orbit", {})
	var sun: Vector3 = orbit.get("sun_direction", Vector3.RIGHT)
	stage.orient(Primordial.planet_axes(sun, float(main.state.get("params", {}).get("axial_tilt_deg", 0.0))))
	main.rig.set_view(atan2(sun.x, sun.z) - VIEW_FROM_SUN, VIEW_LAT, 1.0 + VIEW_DIST)
	_ends = stage.transform.affine_inverse() * (main.rig.view_transform() as Transform3D)
	# On the globe while it is still hidden, so that the renderer prepares the two together now
	# and not under the flash.
	_globe_lava = stage.material("molten_globe")
	main.globe.cover(_globe_lava)


func _take_over() -> void:
	if _taken:
		return
	_taken = true
	stage.body.visible = false
	main.world_root.visible = true
	# The main scene's own light and shade on its globe, under the film's bloom.
	var env: Environment = main.world_env.environment.duplicate()
	env.background_color = Color.BLACK
	stage.use_environment(env)
	var turned := PackedVector4Array()
	for i in 6:
		var p := stage.axes_now() * Vector3(_strikes[i].x, _strikes[i].y, _strikes[i].z)
		turned.append(Vector4(p.x, p.y, p.z, _strikes[i].w))
	_globe_lava.set_shader_parameter("strikes", turned)


func _finish() -> void:
	playing = false
	_say("end")
	if main != null and is_instance_valid(main):
		if _aimed:
			main.globe.uncover()
		main.globe.set_sky_shown(1.0)
		main.opened(stage.axes_now())
	Primordial.dismiss()
	finished.emit()
	queue_free()


# --- The picture at a moment ---------------------------------------------------------

static func _ramp(a: float, b: float, x: float) -> float:
	return smoothstep(a, b, x)


# How large the body is, how far from round, how hot.
static func radius_at(x: float) -> float:
	var r := 0.07 * _ramp(2.2, 3.6, x) + 0.27 * _ramp(3.0, FIRST, x) + 0.08 * _ramp(FIRST, FIRST + 1.6, x)
	r += 0.18 * _ramp(FIRST, SECOND, x) + 0.11 * _ramp(SECOND, SECOND + 1.8, x) + 0.16 * _ramp(SECOND, GIANT, x)
	return r + 0.13 * _ramp(GIANT, TAKEOVER, x)


static func melt_at(x: float) -> float:
	var m := 0.30 * _ramp(3.0, 8.0, x)
	for g in GREAT:
		var age: float = x - float(g["at"])
		if age > 0.0:
			m += (1.0 - m) * (0.45 if g["at"] < GIANT else 1.0) * _ramp(0.0, 0.5, age) * (1.0 if g["at"] == GIANT else exp(-age * 0.14))
	return m * (1.0 - _ramp(GIANT + 0.3, BARE_TO - 1.8, x))


# The camera's flight in the field's axes, round the middle: bearing from the star (degrees),
# height (degrees), distance.
const FLIGHT := [
	[0.0, 170.0, 24.0, 12.6], [6.0, 158.0, 17.0, 6.6], [FIRST, 146.0, 13.0, 3.7], [SECOND, 131.0, 10.0, 3.5],
	[GIANT - 1.0, 116.0, 8.0, 4.0], [GIANT + 1.6, 109.0, 9.0, 5.1], [SWING_FROM + 1.0, 104.0, 9.0, 4.9],
]


func _camera(x: float) -> Transform3D:
	var a: Array = FLIGHT[0]
	var b: Array = FLIGHT[-1]
	var pts := []
	for k in FLIGHT:
		pts.append(k)
	var i := 0
	while i < pts.size() - 2 and x > float(pts[i + 1][0]):
		i += 1
	a = pts[i]
	b = pts[i + 1]
	var before: Array = pts[maxi(i - 1, 0)]
	var after: Array = pts[mini(i + 2, pts.size() - 1)]
	var span := float(b[0]) - float(a[0])
	var u := clampf((x - float(a[0])) / span, 0.0, 1.0)
	var at := []
	for c in [1, 2, 3]:
		at.append(cubic_interpolate_in_time(float(a[c]), float(b[c]), float(before[c]), float(after[c]), u, span,
				float(before[0]) - float(a[0]) if i > 0 else -span, float(after[0]) - float(a[0]) if after != b else span * 2.0))
	var az := deg_to_rad(at[0])
	var el := deg_to_rad(at[1])
	var dir := Vector3(cos(az) * cos(el), sin(el), sin(az) * cos(el))
	var d: float = at[2]
	var up := Vector3.UP.rotated(Vector3(1, 0, 0), 0.10 * (1.0 - _ramp(4.0, 20.0, x)))
	var swing := Primordial._ease(clampf((x - SWING_FROM) / (END - 0.4 - SWING_FROM), 0.0, 1.0))
	if swing > 0.0 and _aimed:
		var home := _ends.origin
		dir = dir.slerp(home.normalized(), swing)
		d = lerpf(d, home.length(), swing)
		up = up.slerp(_ends.basis.y, swing)
	var pose := Transform3D(Basis.looking_at(-dir, up), dir * d)
	if swing > 0.0 and _aimed:
		# What is left between looking at the middle and the main camera's exact aim.
		var last := Basis.looking_at(-_ends.origin, _ends.basis.y)
		var rest := (last.inverse() * _ends.basis).get_rotation_quaternion()
		pose.basis = pose.basis * Basis(Quaternion.IDENTITY.slerp(rest, swing))
	# Out of the title's framing.
	var leave := Primordial._ease(clampf(x / 6.0, 0.0, 1.0))
	if leave < 1.0:
		pose = Transform3D(Basis(_from.basis.get_rotation_quaternion().slerp(pose.basis.get_rotation_quaternion(), leave)),
			_from.origin.lerp(pose.origin, leave))
	# The blows are felt.
	for g in GREAT:
		var age: float = x - float(g["at"])
		if age > 0.0 and age < 3.0 and x < BARE_FROM + 1.0:
			var k: float = float(g["burst"]) * 0.0065 * exp(-age * 2.1) * _ramp(0.0, 0.05, age)
			pose.basis = pose.basis * Basis.from_euler(Vector3(sin(age * 41.0) * k, sin(age * 33.0 + 1.0) * k, sin(age * 27.0) * k * 0.6))
	return pose


# The face a great body strikes: toward the camera, off to one side of it.
func _strike_dir(g: Dictionary) -> Vector3:
	var pose := _camera(float(g["at"]))
	var toward := pose.origin.normalized()
	return (toward * 0.62 + pose.basis.x * float(g["across"]) + pose.basis.y * float(g["up"])).normalized()


func _show(x: float) -> void:
	stage.field("film_time", minf(x, 1e6))
	var r := radius_at(x)
	var melt := melt_at(x)
	stage.film_pose(_camera(x))
	stage.part_rocks(x)
	stage.field("body_radius", r)
	_show_impacts(x, r)
	if not _taken:
		var m := stage.body_material
		stage.body.visible = r > 0.001
		m.set_shader_parameter("body_radius", r)
		m.set_shader_parameter("lumps", 0.62 * (1.0 - _ramp(3.0, SECOND, x)) + 0.10 * (1.0 - _ramp(SECOND, GIANT, x)))
		m.set_shader_parameter("melt", melt)
		m.set_shader_parameter("lava_time", _lava)
		m.set_shader_parameter("strikes", _strikes)
		m.set_shader_parameter("strike_heat", _heats)
	elif _globe_lava != null:
		var bare := clampf((x - BARE_FROM) / (BARE_TO - BARE_FROM), 0.0, 1.0)
		_globe_lava.set_shader_parameter("bare", bare * bare * (3.0 - 2.0 * bare))
		_globe_lava.set_shader_parameter("melt", melt)
		_globe_lava.set_shader_parameter("lava_time", _lava)
		_globe_lava.set_shader_parameter("strike_heat", _heats)
		main.globe.set_sky_shown(_ramp(BARE_FROM + 2.5, END - 1.0, x))
		if bare >= 1.0:
			main.globe.uncover()
			_globe_lava = null
		_settle(x)
	stage.all("body_light", Vector2(melt * 1.5 * _ramp(0.02, 0.2, r), maxf(r, 0.02)))
	stage.halo().set_shader_parameter("body_radius", r)
	stage.halo().set_shader_parameter("amount", melt * 0.85 * _ramp(0.05, 0.4, r))
	stage.halo().set_shader_parameter("turn", _lava)
	if not skipped and not reduced:   # a skip goes to the end without the cues between
		_say_by(x)


# The young system thins out round the finished planet, and the stage's grade becomes the main
# scene's, so the last picture is the main scene's first.
func _settle(x: float) -> void:
	var left := 1.0 - _ramp(BARE_FROM + 0.5, END - 1.2, x)
	stage.scenery(left)
	stage.star_quad().set_shader_parameter("disc", lerpf(0.5, 1.5, left))
	stage.star_quad().set_shader_parameter("amount", left)
	var home: Environment = main.world_env.environment
	stage.env.background_color = Color.BLACK.lerp(home.background_color, 1.0 - left)
	stage.env.glow_intensity = lerpf(home.glow_intensity, 0.62, left)
	stage.env.glow_strength = lerpf(home.glow_strength, 0.95, left)
	stage.env.glow_hdr_threshold = lerpf(home.glow_hdr_threshold, 0.95, left)
	stage.env.glow_bloom = lerpf(home.glow_bloom, 0.04, left)


func _show_impacts(x: float, r: float) -> void:
	for i in GREAT.size():
		var g: Dictionary = GREAT[i]
		var dir: Vector3 = _dirs[i]
		var age: float = x - float(g["at"])
		var size: float = g["size"]
		var rock: MeshInstance3D = stage.impactors[i]
		var near := clampf(-age / APPROACH, 0.0, 1.0)
		rock.visible = age > -APPROACH and age < 0.18
		if rock.visible:
			# Falling: slow far out, fast at the end, bending in with the planet's pull.
			var gone := pow(near, 0.72)
			var side := dir.cross(Vector3.UP).normalized() * (1.0 if float(g["across"]) > 0.0 else -1.0)
			var at := dir * (r + size * 0.55 + gone * 6.5) - side * gone * gone * 3.4 + Vector3.UP * gone * gone * 1.6
			if age > 0.0:
				at = dir * (r + size * 0.55 - age * 5.0 * size)
			rock.position = at
			var turn := Basis(Vector3(0.3, 1.0, 0.4 * i).normalized(), 1.7 * i + near * 2.6)
			rock.basis = turn.scaled(Vector3.ONE * size * smoothstep(1.0, 0.86, near))
			var m := rock.material_override as ShaderMaterial
			m.set_shader_parameter("glow_side", 1.1 * _ramp(0.45, 0.0, near))
			m.set_shader_parameter("heat", 0.5 * _ramp(0.12, 0.0, near))
		var b: Primordial.Burst = stage.bursts[i]
		if age >= 0.0 and age < 9.0:
			var life := 1.0 + 0.35 * i
			b.aim(dir * r * 0.96, dir, float(g["burst"]), 0.55 + 0.15 * i, 0.10 + 0.10 * i, life)
			b.pieces.set_shader_parameter("piece", 0.75 - 0.24 * i)
			b.show_age(age)
		else:
			b.show_age(-1.0)
		_strikes[i] = Vector4(dir.x, dir.y, dir.z, float(g["wide"]))
		var hot := (float(g["heat"]) * exp(-age * (0.42 if i < 2 else 0.80))) if age >= 0.0 else 0.0
		var wave := (1.5 if i == 2 else 0.7) * exp(-age * 0.75) if age >= 0.0 else 0.0
		_heats[i] = Vector4(hot, maxf(age, 0.0) * 0.95, wave, 0.0)
	# The rain of smaller bodies between them.
	for s in 3:
		var n := floori((x / STRIKE_EVERY - s) / 3.0)
		var began := (n * 3 + s) * STRIKE_EVERY
		var age := x - began
		var dir := Vector3(sin(n * 12.9 + s * 4.1), sin(n * 7.3 + s * 2.7) * 0.7, cos(n * 5.1 + s * 9.7)).normalized()
		_strikes[3 + s] = Vector4(dir.x, dir.y, dir.z, 0.16)
		var on := 1.0 if began > 4.0 and began < GIANT - 0.4 else 0.0
		_heats[3 + s] = Vector4(1.1 * exp(-age * 1.6) * _ramp(0.0, 0.08, age) * on * _ramp(3.0 * STRIKE_EVERY, 2.2 * STRIKE_EVERY, age), 0.0, 0.0, 0.0)
	var a0: float = x - GIANT
	var light := 0.0
	var at := Vector3.ZERO
	for i in GREAT.size():
		var age: float = x - float(GREAT[i]["at"])
		if age >= 0.0:
			light = float(GREAT[i]["burst"]) * 9.0 * exp(-age * 2.4)
			at = (_dirs[i] as Vector3) * r * 1.25
	stage.flash(0, at, light if a0 < 6.0 else 0.0)


# --- The sound ------------------------------------------------------------------------
# The score is written to these times (tools/score.py, the_formation), a part for each cue.

func _say_by(x: float) -> void:
	for cue in [["gather", 0.05], ["first", FIRST], ["second", SECOND], ["fall", GIANT - APPROACH], ["giant", GIANT], ["reveal", BARE_FROM]]:
		if x >= float(cue[1]):
			_say(cue[0])


func _say(cue: String) -> void:
	if _said.has(cue):
		return
	_said[cue] = true
	if Game.soundscape:
		Game.soundscape.opening(cue)
