# The close views of the age of life: what the camera finds when it comes all the way down. The film is
# cut, as a documentary's is: something that belongs to the place sweeps over the picture, and behind it
# stands a scene of its own, with its own camera, light and sky, in a small world measured in metres. The
# picture is solid from edge to edge. While it covers the screen the planet behind it is not drawn; on the
# way out the planet comes back behind another sweep, and is where it was left.
#
# Which scene is played, and how it is made up, is chosen from what the world is like there (LifeSetting,
# LifeCasting); the scenes are in life_scenes/. The living things in them are an artist's, not the
# simulation's: it counts no species. The models are built by assets/art/src/early_life.py and its
# neighbours; the shaders are in assets/shaders/life.
class_name LifeStage
extends RefCounted

# What sweeps over the picture (life_wipe.gdshader).
enum { SEA_LINE, WAVE, SNOW, DUST, LEAVES, SMOKE, CALM }

const OPEN_S := {SEA_LINE: 1.15, WAVE: 1.0, SNOW: 1.1, DUST: 1.1, LEAVES: 0.85, SMOKE: 1.2, CALM: 0.8}
const CLOSE_S := 0.95
const PASS_S := 1.1                      # a sweep from one of a scene's own shots to the next
const MATTER := {SEA_LINE: [Color(0.90, 0.97, 0.98), Color(0.20, 0.52, 0.56)], WAVE: [Color(0.93, 0.97, 0.98), Color(0.26, 0.50, 0.54)],
	SNOW: [Color(0.95, 0.97, 1.0), Color(0.66, 0.73, 0.82)], DUST: [Color(0.84, 0.71, 0.52), Color(0.50, 0.38, 0.25)],
	LEAVES: [Color(0.20, 0.27, 0.11), Color(0.020, 0.030, 0.014)], SMOKE: [Color(0.55, 0.55, 0.56), Color(0.12, 0.12, 0.13)],
	CALM: [Color.BLACK, Color.BLACK]}
const RIVERS_MS := 5000                  # the longest it waits for the land's rivers
const SETTLE := 60                       # frames a scene stands before it is first drawn, out of sight
const FAMILIES := ["microbes", "pioneers", "seafloor", "swimmers", "scuttler", "mudwalker", "grazers", "shaggy", "maker", "learner", "watcher", "gatherer", "pointer"]

static var _models := {}                 # "family/Object" -> Mesh

var main: Node
var scene: LifeScene
var setting: Dictionary = {}
var caption := ""                        # what is being looked at, for the line under the title
var cue := ""                            # a sound asked for this frame ("knap", "plunge", "surface"..)

var _port: SubViewport
var _picture: TextureRect
var _over: ShaderMaterial
var _cam: Camera3D
var _sun: DirectionalLight3D
var _fill: DirectionalLight3D            # what the open ground and sky throw back on bodies in their own shade
var _env: Environment
var _sky: ShaderMaterial
var _key := 0
var _steps: Array[Callable] = []         # what is left to do before it can be built: one thing a frame, so that no frame waits
var _task := -1                          # the scene is being built
var _since := 0                          # when it was asked for (ms)
var _stands := false                     # and has been put up
var _s := 0.0                            # seconds into the scene
var _left := INF                         # and until it closes
var _told := false                       # show_at gave the time this frame
var _want := false
var _closing := false
var _shown := 0.0
var _warm := 0
var _covering := false
var _pace := 16.0                        # milliseconds a frame takes, of late
var _drawn_us := 0
var _rests := false                      # the scene keeps its last picture for this frame
var _kept := {}                          # chapter -> its setting, as it was when it was lived


func setup(m: Node) -> void:
	main = m


# Loads the models and the scenes' scripts ahead of the first that needs them, off the main thread.
static func fetch() -> void:
	for path: String in FAMILIES.map(_path) + LifeCasting.scripts():
		if not ResourceLoader.has_cached(path) and ResourceLoader.load_threaded_get_status(path) == ResourceLoader.THREAD_LOAD_INVALID_RESOURCE:
			ResourceLoader.load_threaded_request(path)


static func _path(family: String) -> String:
	return "res://assets/art/life/%s.glb" % family


# A family as it was built, bones and all.
static func figure(family: String) -> PackedScene:
	if not _models.has(family + "/"):
		_models[family + "/"] = ResourceLoader.load_threaded_get(_path(family)) if ResourceLoader.load_threaded_get_status(_path(family)) != ResourceLoader.THREAD_LOAD_INVALID_RESOURCE else load(_path(family))
	return _models[family + "/"]


static func model(family: String, object: String) -> Mesh:
	if not _models.has("%s/%s" % [family, object]):
		var top := figure(family).instantiate()
		for n in top.find_children("*", "MeshInstance3D", true, false):
			_models["%s/%s" % [family, n.name]] = (n as MeshInstance3D).mesh
		top.free()
	return _models.get("%s/%s" % [family, object])


# --- What the journey asks for ---------------------------------------------------------------------

func prepare(chapter: Dictionary, passage: Dictionary) -> void:
	if float(passage.get("close", -1.0)) < 0.0:
		dismiss()
		return
	var key := hash([chapter["kind"], chapter.get("years", 0), chapter.get("place", Vector3.UP), UiMotion.reduced()])
	if key == _key:
		return
	dismiss()
	_key = key
	_since = Time.get_ticks_msec()
	_steps.append(func():
		# A chapter seen again is seen in the world it happened in, whatever has been done to the land since.
		if not _kept.has(key):
			var at := chapter.duplicate()
			at["place"] = passage.get("ends", chapter["place"])
			_kept[key] = LifeSetting.read(main, at)
		_plan(_kept[key]))


# A scene for this setting, now.
func put_up(what: Dictionary, key := 1) -> void:
	_key = key
	_plan(what)
	_get_on(true)


# What it takes to build it beside the game: everything that has to be loaded is, first, and from here.
func _plan(what: Dictionary) -> void:
	setting = what
	_steps.append(func():
		scene = LifeCasting.scene(setting)
		if scene == null:
			dismiss()
		else:
			scene.calm = UiMotion.reduced())
	_steps.append(SceneryAssets.load_all)
	for file: String in LifeScene.SHADERS:
		_steps.append(LifeScene.fetch.bind(file))
	for f: String in FAMILIES:
		_steps.append(figure.bind(f))
	_steps.append(_set_up)
	_steps.append(func(): _task = WorkerThreadPool.add_task(scene.make, true, "LifeStage"))


# The place is read once the land lies there with its rivers in it: in the ages a loaded world has none for a moment.
func _known() -> bool:
	return not setting.is_empty() or _steps.is_empty() or main.get("society_view") == null or _kept.has(_key) or not main.in_ages() \
		or not main.society_view.planet_rivers_behind() or Time.get_ticks_msec() - _since > RIVERS_MS


# The next of the steps, or all of them. Those that find their work done take no frame of their own.
func _get_on(all := false) -> void:
	var from := Time.get_ticks_usec()
	while not _steps.is_empty() and (all or Time.get_ticks_usec() - from < 1500):
		(_steps.pop_front() as Callable).call()


# Another planet: nothing of the last one's ages is kept.
func forget() -> void:
	dismiss()
	_kept.clear()


# The scene is `s` seconds in, and closes in `left` seconds.
func show_at(s: float, left: float) -> void:
	if _key == 0:
		return
	_want = s >= 0.0 and left > 0.0
	_s = maxf(s, 0.0)
	_left = left
	_told = true


func active() -> bool:
	return _key != 0


# It is to be seen now, and is still being built.
func awaited() -> bool:
	return _want and not _stands


# Nothing of the planet can be seen behind it.
func covers() -> bool:
	return scene != null and _shown >= 1.0


func shown() -> float:
	return _shown


# How far under the sea the view is, 0 to 1.
func depth() -> float:
	return _shown if scene != null and _stands and bool(scene.shots[scene.shot_at(_s)].get("sea", false)) else 0.0


# What is heard there: [wind, embers, the sea on its shore, the sea from under it] (soundscape.gd BEDS).
func hears() -> Array:
	if scene == null or not _stands:
		return [0.0, 0.0, 0.0, 0.0]
	var plan := scene.shots[scene.shot_at(_s)]
	return [0.0, 0.0, 0.0, 0.60] if bool(plan.get("sea", false)) else plan.get("hear", scene.hear)


func leave(now := false) -> void:
	_want = false
	if now:
		_shown = 0.0
		_lay_over()


func dismiss() -> void:
	_want = false
	_shown = 0.0
	_closing = false
	_s = 0.0
	_left = INF
	_key = 0
	setting = {}
	_warm = 0
	caption = ""
	cue = ""
	_cover(false)
	_steps.clear()
	_wait_for_it()
	if scene != null:
		if _stands:
			scene.root.queue_free()
		else:
			scene.root.free()
		scene.shots.clear()
		scene = null
	_stands = false
	if _port != null:
		_port.render_target_update_mode = SubViewport.UPDATE_DISABLED
		_picture.visible = false


# Until the scene is built. What builds it now and then waits for the renderer, which answers from here.
func _wait_for_it() -> void:
	if _task < 0:
		return
	while not WorkerThreadPool.is_task_completed(_task):
		RenderingServer.force_sync()
		OS.delay_msec(1)
	WorkerThreadPool.wait_for_task_completion(_task)
	_task = -1


# Built: it can stand in its own world. `now` waits for it.
func _come_to_stand(now := false) -> bool:
	if _stands:
		return true
	if _task < 0 or not (now or WorkerThreadPool.is_task_completed(_task)):
		return false
	_wait_for_it()
	_port.add_child(scene.root)
	_stands = true
	# Each shot is drawn once out of sight, so that nothing has to be made ready when it is cut to; but not at
	# once: what stands there is first built for on the renderer's worker threads.
	_warm = scene.shots.size() + SETTLE
	_play(0.0, 0.0)
	return true


func advance(delta: float) -> void:
	cue = ""
	if _key == 0 or not _known():
		return
	_get_on(_want)
	if not _come_to_stand(_want):
		return
	var was := _shown
	var open: float = OPEN_S[scene.opens]
	if _told and _want:
		_shown = clampf(minf(_s / open, _left / CLOSE_S), 0.0, 1.0)
		_closing = _left < CLOSE_S
	else:
		_s += delta
		_shown = move_toward(_shown, 1.0 if _want else 0.0, maxf(delta, 0.0) / (open if _want else CLOSE_S))
		_closing = not _want
	_told = false
	if _shown > 0.0:
		var deep := depth() > 0.0
		_play(_s, delta)
		if was <= 0.0:
			cue = "plunge" if deep else "sweep"
		elif was >= 1.0 and _shown < 1.0:
			cue = "surface" if deep else "sweep"
		elif deep and depth() <= 0.0:
			cue = "surface"
		elif cue == "":
			cue = scene.cue
	elif _warm > 0 and _warm <= scene.shots.size():
		_play(float(scene.shots[scene.shots.size() - _warm]["from"]) + 0.6, 0.0)
	caption = ""
	if _shown > 0.5:
		for line in scene.words:
			if _s >= line[0] and _s < line[1]:
				caption = line[2]
	_lay_over()
	if _warm > 0:
		_warm -= 1
	if was > 0.0 and _shown <= 0.0 and not _want:
		dismiss.call_deferred()   # seen, and gone from the picture: nothing of it is kept


func _play(s: float, delta: float) -> void:
	var size: Vector2i = main.get_window().size
	if _port.size != size and size.x > 8 and size.y > 8:
		_port.size = size
	if scene.play(s, delta, _cam) or scene.relit:
		_light_up(scene.shots[scene.shot_at(s)])


func _lay_over() -> void:
	if _port == null:
		return
	var seen := _shown > 0.0
	_picture.visible = seen
	var warming := _warm > 0 and scene != null and _warm <= scene.shots.size()
	# While something sweeps over the picture both worlds are drawn. Where that is too much for sixty frames a
	# second, the scene is drawn on every other one: the planet beside it keeps its pace.
	var now := Time.get_ticks_usec()
	_pace = lerpf(_pace, (now - _drawn_us) / 1000.0, 0.25) if _drawn_us > 0 and now - _drawn_us < 200000 else 16.0
	_drawn_us = now
	_rests = seen and _shown < 1.0 and _pace > 21.0 and not _rests
	_port.render_target_update_mode = SubViewport.UPDATE_ALWAYS if (seen or warming) and not _rests else SubViewport.UPDATE_DISABLED
	if seen and scene != null:
		var kind: int = scene.closes if _closing else scene.opens
		if scene.calm:
			kind = CALM
		_over.set_shader_parameter("passing", -1.0)
		for turn: Dictionary in scene.turns:
			var gone := (_s - float(turn["at"])) / PASS_S + 0.5
			if gone > 0.0 and gone < 1.0 and not scene.calm:
				kind = turn["kind"]
				_over.set_shader_parameter("passing", gone)
		_over.set_shader_parameter("shown", _shown)
		_over.set_shader_parameter("kind", kind)
		_over.set_shader_parameter("leaving", _closing)
		_over.set_shader_parameter("clock", _s)
		_over.set_shader_parameter("mirrored", scene.mirrored)
		_over.set_shader_parameter("aspect", float(_port.size.x) / maxf(_port.size.y, 1.0))
		var tones: Array = scene.matter.get(kind, MATTER[kind])
		_over.set_shader_parameter("light", tones[0])
		_over.set_shader_parameter("dark", tones[1])
	_cover(covers())


# While the scene fills the picture the planet behind it need not be drawn.
func _cover(on: bool) -> void:
	if on == _covering:
		return
	_covering = on
	main.get_viewport().disable_3d = on


# --- The stage -------------------------------------------------------------------------------------------

func _set_up() -> void:
	if _port == null:
		_port = SubViewport.new()
		_port.name = "LifeStage"
		_port.own_world_3d = true
		_port.transparent_bg = false
		_port.use_debanding = true
		_port.handle_input_locally = false
		_port.gui_disable_input = true
		_port.positional_shadow_atlas_size = 0
		_port.render_target_update_mode = SubViewport.UPDATE_DISABLED   # (_lay_over)
		main.add_child(_port)
		_env = Environment.new()
		_env.tonemap_mode = Environment.TONE_MAPPER_ACES
		_env.tonemap_white = 6.0
		_env.adjustment_enabled = true
		_env.adjustment_brightness = 1.02
		_env.adjustment_contrast = 1.05
		_env.adjustment_saturation = 1.07
		_sky = ShaderMaterial.new()
		_sky.shader = load("res://assets/shaders/life/life_sky.gdshader")
		_sky.set_shader_parameter("cosmic", LifeScene.COSMIC)
		_env.sky = Sky.new()
		_env.sky.sky_material = _sky
		_env.sky.radiance_size = Sky.RADIANCE_SIZE_128
		_env.sky.process_mode = Sky.PROCESS_MODE_INCREMENTAL
		var held := WorldEnvironment.new()
		held.environment = _env
		_port.add_child(held)
		_cam = Camera3D.new()
		_cam.attributes = CameraAttributesPractical.new()
		_port.add_child(_cam)
		_sun = DirectionalLight3D.new()
		_sun.shadow_enabled = true
		_sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
		_sun.shadow_blur = 1.4
		_port.add_child(_sun)
		_fill = DirectionalLight3D.new()
		_fill.sky_mode = DirectionalLight3D.SKY_MODE_LIGHT_ONLY
		_fill.light_specular = 0.25
		_port.add_child(_fill)
		_picture = TextureRect.new()
		_picture.name = "Close"
		_picture.texture = _port.get_texture()
		_picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		_picture.stretch_mode = TextureRect.STRETCH_SCALE
		_picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_picture.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		_picture.visible = false
		_over = ShaderMaterial.new()
		_over.shader = load("res://assets/shaders/life/life_wipe.gdshader")
		_over.set_shader_parameter("cosmic", LifeScene.COSMIC)
		_picture.material = _over
		main.journey.hud.add_child(_picture)
		main.journey.hud.move_child(_picture, 0)
	var big: Viewport = main.get_viewport()
	_port.size = Vector2i(big.get_visible_rect().size) if big.get_window() == null else big.get_window().size
	_port.msaa_3d = big.msaa_3d if big.msaa_3d != Viewport.MSAA_DISABLED else Viewport.MSAA_2X
	_port.scaling_3d_mode = big.scaling_3d_mode
	_port.scaling_3d_scale = big.scaling_3d_scale


# The light and the air of a shot. look: {sky, sun: [direction, colour, energy], fill, ambient: [colour,
# energy], sky_light, shadow_m, ssao: metres, glow, exposure, near, far}
func _light_up(plan: Dictionary) -> void:
	var look: Dictionary = plan["look"]
	var fine := GraphicsQuality.level() != GraphicsQuality.LOW
	var open := look.has("sky")
	_env.background_mode = Environment.BG_SKY if open else Environment.BG_COLOR
	_env.background_color = Color.BLACK
	if open:
		for k in look["sky"]:
			_sky.set_shader_parameter(k, look["sky"][k])
	_env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY if open else Environment.AMBIENT_SOURCE_COLOR
	_env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY if open else Environment.REFLECTION_SOURCE_DISABLED
	var ambient: Array = look.get("ambient", [Color(0.6, 0.7, 0.8), 1.0])
	_env.ambient_light_color = ambient[0]
	_env.ambient_light_energy = look.get("sky_light", 1.0) if open else ambient[1]
	_env.ambient_light_sky_contribution = 1.0
	_env.tonemap_exposure = look.get("exposure", 0.98)
	_env.adjustment_saturation = look.get("saturation", 1.07)
	_env.adjustment_contrast = look.get("contrast", 1.05)
	_env.glow_enabled = float(look.get("glow", 0.25)) > 0.0
	_env.glow_normalized = true
	_env.glow_intensity = look.get("glow", 0.25)
	_env.glow_bloom = 0.04
	_env.glow_hdr_threshold = 1.1
	_env.ssao_enabled = fine and float(look.get("ssao", 0.0)) > 0.0
	_env.ssao_radius = look.get("ssao", 0.3)
	_env.ssao_intensity = 1.6
	var sun: Array = look.get("sun", [])
	_sun.visible = not sun.is_empty()
	if _sun.visible:
		var toward: Vector3 = (sun[0] as Vector3).normalized()
		_sun.look_at_from_position(Vector3.ZERO, -toward, Vector3.UP if absf(toward.y) < 0.99 else Vector3.BACK)
		_sun.light_color = sun[1]
		_sun.light_energy = sun[2]
		_sun.directional_shadow_max_distance = look.get("shadow_m", 16.0)
		_sun.directional_shadow_split_1 = 0.08
		_sun.directional_shadow_split_2 = 0.22
		_sun.directional_shadow_split_3 = 0.50
		_sun.directional_shadow_fade_start = 0.9
		_sun.shadow_bias = 0.02 * clampf(float(look.get("shadow_m", 16.0)) / 16.0, 0.12, 2.0)
		_sun.shadow_normal_bias = 1.0
		_sun.light_angular_distance = 0.5
		_fill.visible = float(look.get("fill", 0.0)) > 0.0
		if _fill.visible:
			_fill.light_color = (sun[1] as Color).lerp(Color(0.85, 0.88, 1.0), 0.45)
			_fill.light_energy = float(look["fill"]) * float(sun[2])
			_fill.rotation = look.get("fill_from", Vector3(-0.30, 0.25, 0.0))
		scene.tell(plan["set"], {"toward_sun": toward})
	else:
		_fill.visible = false
	_cam.near = look.get("near", 0.05)
	_cam.far = look.get("far", 90.0 if not open else 90000.0)
	var lens := _cam.attributes as CameraAttributesPractical
	var soft := plan.has("focus") and fine
	lens.dof_blur_far_enabled = soft
	lens.dof_blur_near_enabled = soft
	lens.dof_blur_amount = look.get("blur", 0.10)
