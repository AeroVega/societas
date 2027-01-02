# The play scene: owns the simulation handle, the globe view, the camera and
# the UI, and moves data between them. It starts with what the title flow
# handed the Game autoload (a new planet or a save slot), or the default
# Earth-like planet when run directly. Simulation logic lives in the C++ core;
# this script only sends commands and displays snapshots.
extends Node3D

signal snapshot_applied(state: Dictionary)

var _built := false  # _ready is done (it takes several frames behind the formation film)

var sim: RefCounted
var globe: Globe
var flat_map: FlatMapView
# Everything drawn on the planet, moved so the camera works near the origin (CameraRig.world_origin).
var world_root: Node3D
var rig: CameraRig
var sun_light: DirectionalLight3D
var _land_contact: MeshInstance3D
var sky_life: SkyLife            # birds by day, fireflies after dark
var wonders := WondersView.new() # the legendary biomes, if the world has any (scripts/wonders_view.gd)
var beast_view: BeastView        # the legendary beasts, if the world has any, near the camera
var wildlife: WildlifeView       # the animals near the ground
var falls_view: FallsView        # the water, foam and mist of the waterfalls close by
var weather_view: WeatherView   # the storms alive now, for the clouds, the air and the sounds
var air: AirView                  # the sky, clouds, haze and weather close to the land
var world_env: WorldEnvironment
var ui: Control
var state: Dictionary = {}
var _groups: Array = []
var _groups_version := -1
var templates: Array = []
var slot_name := ""        # the save slot this planet was last saved to or loaded from
var travel: Travel             # the one way to a place (travel.gd)
var playtest: PlaytestTools   # the event trace, the bug bundle and developer mode's switches
var pause_menu: PauseMenu
var _autosave: Timer
var _saves_seen := 0
var _dev_sent = null  # the developer-mode value last sent to the core, until a snapshot shows it

# The tools that shape the planet before the age of life, and the one in use.
var hand: WorldHand
var water_preview: WaterPreview   # the forecast of the water (ui/water_preview.gd)
var weather_preview: WeatherPreview   # the climate and weather preview (ui/weather_preview.gd)
var craft := {}   # SimCore.get_craft: the volcanoes, craters, riches and story (fetched as they change)
# Light and grade: far (orbit, overlays) as it was, near (the close land) warmer and richer.
const SUN_COLOUR_FAR := Color(1.0, 0.965, 0.91)
const SUN_COLOUR_NEAR := Color(1.0, 0.905, 0.76)
const AMBIENT_FAR := Color(0.11, 0.17, 0.30)
const AMBIENT_NEAR := Color(0.12, 0.20, 0.36)
const AMBIENT_AIR := Color(0.50, 0.56, 0.62)
const SPACE := Color(0.008, 0.012, 0.024)
# One pulse over the whole planet (sim/fate.h, ActKind).
const ERODE := 4
const DRIFT := 5
const PLATE_MAP_SIZE := Vector2i(1024, 512)
var plate_info := {}           # SimCore.plate_info, fetched when the plates change
var _plate_serial := -1
# Capabilities You Can See: the knowledge layer. Which knowledge it shows (sim/knowledge.h's
# ids: the practices, then sailing and bridges), what the core says of each, and the key of
# the picture last sent, so it is redrawn only when the spread or the choice changes.
const KNOWLEDGE_MAP_SIZE := Vector2i(1024, 512)
var knowledge_shown := 5
var knowledge_info: Array = []
var _knowledge_key := ""
# A Ledger for a Growing World: the society views' picture (SimCore.society_map) and the
# ledger's rows (SimCore.ledger_book), each built on a worker thread from the held snapshot,
# at most every SOCIETY_MIN_MS, and only while a society view shows or the ledger or the
# outliner needs them. The main thread only uploads the picture.
const SOCIETY_MAP_SIZE := Vector2i(2048, 1024)
const SOCIETY_MIN_MS := 400
var _society_task := -1
var _society_bytes := PackedByteArray()
var _society_view_built := -1
var _society_task_gen := 0
var _society_key := ""
var _society_ms := -100000
var _society_tex: ImageTexture
var ledger_book := {}            # the latest rows (SimCore.ledger_book's columns)
var _ledger_task := -1
var _ledger_result := {}
var _ledger_task_gen := 0
var _ledger_key := ""
var _ledger_ms := -100000
var _planet_gen := 0
var _plate_map_serial := -1
var _stars: GeometryInstance3D
signal ledger_changed
var ledger_panel: LedgerPanel
var outliner: Outliner
var news_feed: NewsFeed
var _plate_refusal := ""
var moon_view: Node3D
var event_view: Node3D
var flow_view: Node3D
var _moon_known := -1        # -1 until a planet's first snapshot; then 0 or 1
var _moon_strike := Vector3.RIGHT
var _fate_seen := -1  # the fate stage last seen for this planet; -1 until its first snapshot
var _safe_ms := -100000  # when the last safe point was saved before a big change
var _safe_ours := false  # the safe point on disk was saved from this planet (not one played before)
var selected_cell := -1

var _version := -1
var _preview_version := -1
var _pending_release := {}
var _left_down := false
var _right_down := false
var _middle_down := false
var _drag_moved := 0.0
var _right_moved := 0.0  # how far the right button has dragged: a right-click without a drag cancels
var _selected_dir := Vector3.ZERO  # the place last clicked (Home turns back to it before the age of life)
var _sun_base := Vector3.RIGHT
var _work_light := 0.0     # 1: the shown sun lights the work of the hand
var _sun_time := 0.0
var _sun_rate := 0.0  # radians per simulated year, about the spin axis
var _sun_lon := 0.0        # the sun's longitude in the planet's frame, as shown
var _sun_decl := 0.0       # and its declination
var _season_phase := 0.0   # the illustrative year: 0 is the depth of the northern winter
var _sky_set := false       # the sky has been placed once for this planet
var _season_cos := 0.0      # the illustrative season shown (0 when the real seasons show)
var flow_time := 0.0       # seconds the view has run while time ran: clouds and currents move with it
var sun_direction := Vector3.RIGHT  # as shown
var illustrative_sky := false  # the day shown is illustrative: the real one turns too fast to follow
var sun_hold := Vector3.ZERO   # tool runs (screenshots): hold the shown sun here; ZERO lets it move
var land_sun := Vector3.ZERO   # the light low over the land (RegionView), and how much of it the camera's distance takes
var land_sun_amount := 0.0
const DISPLAY_DAY_S := 20.0
const DISPLAY_YEAR_S := 60.0
var _automation: Node = null
var _planet_gate_version := -1   # snapshots up to this version show the planet before a new or load
var _planet_wanted := 0         # the new-planet or load request the view waits for (SimCore.planet_requested)
var last_edit_ms := -100000    # the rain ripple captures the globe before an edit

# Part 2 (sprint 5): the commit, the journey through the ages (scripts/life), the homeland's close-up view,
# naming the species, the history and the one power of this age, paid rain.
var region_view: RegionView
var journey: LifeJourney
var commit_panel: CommitPanel
var start_picker: StartPicker
var name_dialog: NameDialog
var history_panel: HistoryPanel
# Sprint 6: the weather tools (0 rain, 1 clear skies; -1 none). A click on
# the land pays for the armed one; the core previews it at the pointer.
# Sprint 7: tool 2 moves a river (RIVER_TOOL), previewed the same way.
const RIVER_TOOL := 2
# Sprint 10: tool 3 raises or lowers the ground (SHAPE_TOOL; one tool, X
# flips it, [ and ] set the depth), tool 4 lays bare salt (REVEAL_TOOL).
const SHAPE_TOOL := 3
const REVEAL_TOOL := 4
# Restless Ground: tool 5 eases the ground (a restless volcano or fault).
const EASE_TOOL := 5
# Weather rule indices in dock order. Water and Land have their own previews.
# Powers That Grow: tools 9 to 12 are weather over years (a wet, dry, warm
# or cold decade); 13 to 16 a great spring, a pass, plague and blight, with
# the core's own preview (power_preview). X opens or closes a pass.
# Living Resources: tool 17 lets a wild plant or herd spread (X flips which).
const WEATHER_SLOTS := [0, 1, -1, -1, -1, -1, 2, 3, 4, 5, 6, 7, 8, -1, -1, -1, -1, -1]
const SPRING_TOOL := 13
const PASS_TOOL := 14
const PLAGUE_TOOL := 15
const BLIGHT_TOOL := 16
const SPREAD_TOOL := 17
const POWER_NAMES := ["Raise a spring", "Open a pass", "Plague", "Blight", "Let wild life spread"]
var pass_open := true
var spread_plant := true  # Living Resources: a wild plant (true) or a wild herd
const SHAPE_STEPS := [25.0, 50.0, 100.0, 200.0]
# Sandbox's broad brush: deeper strokes reach more rings (land_tools.h kBroadRings).
const BROAD_STEPS := [25.0, 50.0, 100.0, 200.0, 300.0, 500.0, 800.0, 1000.0, 1500.0, 2000.0]
# Sandbox: how wide a stroke reaches, in rings beyond the first (up to a range of mountains or a basin).
const BROAD_REACH := [0, 1, 2, 4, 8, 16, 30]
var shape_reach := 0
var shape_raise := true
var shape_step := 100.0
var weather_tool := -1
var _frame_weather := false
var weather_for := -1   # the community the armed weather is meant for, whose forecast always shows (-1 none)
var weather_target := Vector3.ZERO  # a pinned forecast keeps its aim as the camera moves
var wind_turn := 0  # -1 left, 0 prevailing wind, 1 right
var chronicles_panel: ChroniclesPanel
var rain_armed: bool:
	get:
		return weather_tool == 0
	set(on):
		weather_tool = 0 if on else (-1 if weather_tool == 0 else weather_tool)
var rain_hover := Vector3.ZERO  # where the armed tool would fall (the pointer on the globe)
var _preview_sent := Vector3.ZERO
var _hover_override := Vector3.ZERO  # scripted runs aim the tool without a pointer (set_tool_target)
var _witness_state := Vector3i(-1, -1, -2)
var _preview_tool_sent := -2
var _preview_asked_ms := 0
var society_view: SocietyView
var _interrupt_seen := -1.0     # the last interrupt shown
var pause_why := ""             # why the interface stopped time ("": the player did)
var _attention_sent := -1
var _overrides_sent := ""
var interface_hidden := false
var _era_seen := -1            # the era last seen for this planet; -1 until its first snapshot
var _jump_progress_serial := -1
var curated_booting := false   # fast-booting the curated ready-made world straight into Chronicles
var boot_status := ""


func _ready() -> void:
	if not ClassDB.class_exists("SimCore"):
		push_error("SimCore missing: build the extension with scons (see README).")
		var label := Label.new()
		label.text = "The simulation extension is missing. Build it with scons, then restart."
		add_child(label)
		return
	if not Game.forming():
		Primordial.dismiss()   # a load, or a tool run: no opening to continue
	_setup_environment()
	world_root = Node3D.new()
	world_root.name = "World"
	world_root.visible = not Game.forming()
	add_child(world_root)
	await step()
	globe = Globe.new()
	globe.name = "Globe"
	world_root.add_child(globe)
	await step()
	rig = CameraRig.new()
	rig.name = "CameraRig"
	add_child(rig)
	rig.setup(self)
	rig.set_thematic_min_dist(float(Game.settings.get("thematic_min_dist", CameraRig.THEMATIC_MIN_DIST)))
	if not Game.forming():
		rig.camera.make_current()
	flat_map = FlatMapView.new()
	add_child(flat_map)
	flat_map.setup(self)
	moon_view = load("res://scripts/moon_view.gd").new()
	moon_view.name = "MoonView"
	world_root.add_child(moon_view)
	moon_view.globe = globe
	sky_life = SkyLife.new()
	sky_life.setup(self)
	world_root.add_child(sky_life)
	wonders.setup(self)
	beast_view = BeastView.new()
	beast_view.setup(self)
	world_root.add_child(beast_view)
	wildlife = WildlifeView.new()
	wildlife.setup(self)
	world_root.add_child(wildlife)
	falls_view = FallsView.new()
	falls_view.setup(self)
	world_root.add_child(falls_view)
	event_view = load("res://scripts/event_view.gd").new()
	event_view.name = "EventView"
	world_root.add_child(event_view)
	event_view.setup(self)
	flow_view = load("res://scripts/flow_view.gd").new()
	flow_view.name = "FlowView"
	world_root.add_child(flow_view)
	flow_view.setup(self)
	await step()
	region_view = RegionView.new()
	region_view.name = "RegionView"
	world_root.add_child(region_view)
	region_view.setup(self)
	await step()
	society_view = SocietyView.new()
	society_view.name = "SocietyView"
	world_root.add_child(society_view)
	await society_view.setup(self)
	await step()
	_apply_view_settings()
	templates = Game.templates

	sim = ClassDB.instantiate("SimCore")
	sim.start()
	var start := Game.take_pending()
	var curated_cfg := {}
	if start.has("load"):
		load_slot(String(start["load"]))
	elif start.has("curated"):
		curated_cfg = start["curated"]
		new_planet(curated_cfg)
		curated_booting = true
		boot_status = "Preparing A World to Begin With: shaping continents and climate…"
	else:
		new_planet(start.get("new", Game.default_config()))

	var ui_layer := CanvasLayer.new()
	ui_layer.name = "UI"
	ui_layer.visible = not Game.forming()
	add_child(ui_layer)
	hand = WorldHand.new(self)
	await step()
	ui = load("res://scripts/ui/hud.gd").new()
	ui.name = "Hud"
	ui_layer.add_child(ui)
	ui.setup(self)
	await step()
	globe.set_overlay(0)
	history_panel = HistoryPanel.new()
	history_panel.setup(self)
	ui.part2.adopt("record", history_panel)
	chronicles_panel = ChroniclesPanel.new()
	chronicles_panel.setup(self)
	ui.part2.adopt("voices", chronicles_panel)
	ledger_panel = LedgerPanel.new()
	ledger_panel.name = "Ledger"
	ui_layer.add_child(ledger_panel)
	ledger_panel.setup(self)
	ledger_panel.theme = Game.theme
	outliner = Outliner.new()
	outliner.name = "Outliner"
	ui_layer.add_child(outliner)
	outliner.setup(self)
	outliner.theme = Game.theme
	news_feed = NewsFeed.new()
	news_feed.name = "NewsFeed"
	ui_layer.add_child(news_feed)
	news_feed.setup(self)
	news_feed.theme = Game.theme
	journey = LifeJourney.new()
	journey.setup(self)
	add_child(journey)
	ui_layer.add_child(journey.hud)
	journey.finished.connect(meet_people)
	name_dialog = NameDialog.new()
	name_dialog.name = "NameDialog"
	ui_layer.add_child(name_dialog)
	name_dialog.setup(self)
	name_dialog.named.connect(_on_named)
	commit_panel = CommitPanel.new()
	commit_panel.name = "CommitPanel"
	ui_layer.add_child(commit_panel)
	commit_panel.setup(self)
	start_picker = StartPicker.new()
	start_picker.name = "StartPicker"
	ui_layer.add_child(start_picker)
	start_picker.setup(self)
	pause_menu = PauseMenu.new()
	pause_menu.name = "PauseMenu"
	ui_layer.add_child(pause_menu)
	pause_menu.setup(self)
	travel = Travel.new()
	add_child(travel)
	travel.setup(self)
	playtest = PlaytestTools.new()
	add_child(playtest)
	playtest.setup(self, ui_layer)
	if Game.soundscape:
		Game.soundscape.enter(self)

	_autosave = Timer.new()
	_autosave.name = "Autosave"
	_autosave.timeout.connect(_on_autosave)
	add_child(_autosave)
	_restart_autosave()
	_built = true
	if curated_booting:
		_finish_curated_world.call_deferred(curated_cfg)
	if Game.forming():
		Game.formation.attach(self)
	elif not world_root.visible:
		opened(Basis.IDENTITY)   # the film gave up waiting before this scene was ready
	Game.settings_changed.connect(_on_settings_changed)

	var args := OS.get_cmdline_user_args()
	if Game.automated and args.size() > 0:
		_automation = load("res://scripts/automation.gd").new()
		_automation.name = "Automation"
		add_child(_automation)
		_automation.setup(self, args)


func _exit_tree() -> void:
	if Game.settings_changed.is_connected(_on_settings_changed):
		Game.settings_changed.disconnect(_on_settings_changed)
	wonders.finish()
	if journey:
		journey.stop()
	if _society_task >= 0:
		WorkerThreadPool.wait_for_task_completion(_society_task)
		_society_task = -1
	if _ledger_task >= 0:
		WorkerThreadPool.wait_for_task_completion(_ledger_task)
		_ledger_task = -1
	if Game.soundscape:
		Game.soundscape.enter(null)
	if sim:
		sim.stop()


func _setup_environment() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = SPACE
	# Subtle deep-space / sky ambient fill so dark valleys and night silhouettes stay legible.
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.11, 0.17, 0.30)
	env.ambient_light_energy = 0.24
	# ACES Filmic tonemapping calibrated for planetary dynamic range without clipping snow/clouds.
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 0.98
	env.tonemap_white = 6.0
	# Subtle HDR glow / bloom (catches solar corona, atmospheric rim, lava, and glowing borders).
	env.glow_enabled = true
	env.glow_normalized = true
	env.glow_intensity = 0.34
	env.glow_strength = 0.68
	env.glow_bloom = 0.06
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_SCREEN
	env.glow_hdr_threshold = 1.22
	env.glow_hdr_scale = 2.0
	env.glow_hdr_luminance_cap = 8.0
	env.set_glow_level(0, 0.0)
	env.set_glow_level(1, 0.25)
	env.set_glow_level(2, 0.85)
	env.set_glow_level(3, 0.65)
	env.set_glow_level(4, 0.30)
	env.set_glow_level(5, 0.12)
	# SSAO for mountain range & river valley crevice depth (radius adapts dynamically with zoom).
	env.ssao_enabled = true
	env.ssao_radius = 0.045
	env.ssao_intensity = 1.35
	env.ssao_power = 1.8
	env.ssao_detail = 0.55
	env.ssao_horizon = 0.08
	env.ssao_sharpness = 0.92
	# SSIL for gentle terrain bounce light in valleys and leeward slopes.
	env.ssil_enabled = true
	env.ssil_radius = 0.10
	env.ssil_intensity = 0.42
	env.ssil_sharpness = 0.90
	env.ssil_normal_rejection = 1.0
	# Cohesive subtle color grading.
	env.adjustment_enabled = true
	env.adjustment_brightness = 1.02
	env.adjustment_contrast = 1.05
	env.adjustment_saturation = 1.07

	world_env = WorldEnvironment.new()
	world_env.name = "WorldEnvironment"
	world_env.environment = env
	add_child(world_env)

	# Physically plausible solar DirectionalLight3D with 4-split soft PCF shadows.
	sun_light = DirectionalLight3D.new()
	sun_light.name = "SunLight"
	sun_light.light_color = Color(1.0, 0.965, 0.91)
	sun_light.light_energy = 2.05
	sun_light.shadow_enabled = true
	sun_light.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
	sun_light.directional_shadow_blend_splits = true
	sun_light.directional_shadow_max_distance = 5.5
	sun_light.directional_shadow_split_1 = 0.08
	sun_light.directional_shadow_split_2 = 0.22
	sun_light.directional_shadow_split_3 = 0.50
	sun_light.shadow_bias = 0.015
	sun_light.shadow_normal_bias = 1.6
	sun_light.shadow_blur = 2.0
	add_child(sun_light)
	_land_contact = MeshInstance3D.new()
	_land_contact.name = "LandContact"
	var quad := QuadMesh.new()
	quad.size = Vector2(2, 2)
	var mat := ShaderMaterial.new()
	mat.shader = preload("res://assets/shaders/land_contact.gdshader")
	quad.material = mat
	_land_contact.mesh = quad
	_land_contact.extra_cull_margin = 16.0
	_land_contact.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_land_contact.visible = false
	add_child(_land_contact)
	GraphicsQuality.apply(get_viewport(), env, sun_light)
	weather_view = WeatherView.new()
	weather_view.setup(self)
	add_child(weather_view)
	air = AirView.new()
	air.setup(self)
	add_child(air)

	_add_starfield()


# The stars the opening shows too (Primordial.star_field).
func _add_starfield() -> void:
	var stars := Primordial.star_field()
	stars.visible = not Game.forming()
	_stars = stars
	add_child(stars)


# --- The formation film (scripts/opening/formation_film.gd) ---------------------------------

# Behind the film the scene is built a part at a time, so the picture keeps moving. Without it,
# this returns at once and _ready runs through.
func step() -> void:
	if Game.forming():
		await get_tree().process_frame


# The planet asked for is made, drawn and read by the interface.
func planet_shown() -> bool:
	return _built and globe.marks_ready() and not _ui_pending and state.get("has_planet", false) and not state.get("busy", false) \
		and int(state.get("planet_serial", 0)) == _planet_wanted and _version > _planet_gate_version


# The film's last picture is this scene's first: its camera takes over, the interface comes in
# and the planet's time starts. The stars keep the places the film showed them in.
func opened(sky: Basis) -> void:
	world_root.visible = true
	var stars := get_node("Stars") as Node3D
	stars.basis = sky
	stars.visible = true
	rig.camera.make_current()
	var layer := get_node("UI") as CanvasLayer
	layer.visible = true
	for c in layer.get_children():
		if c is Control and c.visible:
			var a: float = c.modulate.a
			c.modulate.a = 0.0
			create_tween().tween_property(c, "modulate:a", a, 0.3 if UiMotion.reduced() else 1.1)
	sim.release_hold()
	Game.onboarding.mark_playable()


# Fast-boots the curated ready-made world through stock simulation stages into
# Chronicles Year 1 while preserving both "Before the age of life" and
# "The first tool users" checkpoints for ordinary campaign play.
func _finish_curated_world(cfg: Dictionary) -> void:
	var serial := _planet_wanted
	if not await _wait_curated(func(): return state.get("has_planet", false) and not state.get("busy", true) and int(state.get("planet_serial", -1)) == serial, 45.0):
		curated_booting = false
		boot_status = ""
		return
	var sugg: Dictionary = sim.start_suggestion()
	if not sugg.is_empty():
		sim.choose_start(sugg["direction"])
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	sim.save_to_file(Game.slot_absolute_path(Game.BEFORE_LIFE_SLOT), "Before the age of life", Game.now_text(), "")
	boot_status = "Preparing A World to Begin With: evolving life and the first communities…"
	_sync_attention()
	sim.begin_ages()
	if not await _wait_curated(func(): return state.has("journey") and not state.get("busy", true), 45.0):
		curated_booting = false
		boot_status = ""
		return
	sim.advance_age(int(state["journey"]["stage"]), true)
	if not await _wait_curated(func(): return locked() and not state.get("busy", true), 45.0):
		curated_booting = false
		boot_status = ""
		return
	save_emergence()
	var species_name := String(cfg.get("species_name", CuratedWorld.DEFAULT_SPECIES)).strip_edges()
	if species_name == "":
		species_name = CuratedWorld.DEFAULT_SPECIES
	sim.name_species(species_name)
	sim.choose_mode(NameDialog.CHRONICLES)
	ui.day_night_enabled = true
	set_paused(true)
	await _wait_curated(func(): return play_mode() == NameDialog.CHRONICLES and String(state.get("species", {}).get("name", "")) != "" and not state.get("busy", true), 15.0)
	if not is_inside_tree():
		return
	curated_booting = false
	boot_status = ""
	if region_view.build(state):
		var home_list: Array = groups()
		var home_dir: Vector3 = home_list[0]["direction"] if not home_list.is_empty() else Vector3.ZERO
		come_down(true, home_dir)
	ui.on_part2_started()
	ui.shell.sync(state)
	ui.shell.welcome()
	Game.onboarding.mark_playable()


func _wait_curated(cond: Callable, seconds: float) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while is_inside_tree() and curated_booting and Time.get_ticks_msec() < end:
		if cond.call():
			return true
		await get_tree().process_frame
	return is_inside_tree() and curated_booting and cond.call()


# --- Commands to the simulation ------------------------------------------------

func new_planet(config: Dictionary) -> void:
	_safe_ours = false
	sim.new_planet(Game.with_template_bytes(config))
	slot_name = ""
	selected_cell = -1
	globe.set_selected(-1)
	_forget_planet()


# Snapshots up to the current version still show the old planet.
func _forget_planet() -> void:
	experimenting = false
	runs = []
	_run_from = -1.0
	_still_at = -1.0
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	sim.keep_safe_point(Game.slot_absolute_path(Game.SAFE_SLOT), "Last safe point")
	_safe_ms = -100000
	_moon_known = -1
	_fate_seen = -1
	_sky_set = false
	_planet_gate_version = sim.latest_version()
	# Sprint 12 (review F10): and only snapshots that answer this request
	# (a publish of the planet before can land after the version above).
	_planet_wanted = sim.planet_requested()
	if event_view:
		event_view.cancel_comet()  # a body in flight belongs to the planet before
		moon_view.cancel()
	if sky_life:
		sky_life.reset()
	if beast_view:
		beast_view.reset()
	if wildlife:
		wildlife.reset()
	if globe:
		globe.set_life_marker(Vector3.UP, 0.0, 1.0)
		globe.set_region(Vector3.UP, 0.0, false, 0.0)
		if Globe.is_society(globe.overlay):
			set_overlay(0)  # another planet: its own views, if it has a society
	if flat_map:
		flat_map.forget()
	_planet_gen += 1
	ledger_book = {}
	_ledger_key = ""
	_society_key = ""
	_knowledge_key = ""
	_plate_serial = -1
	_plate_map_serial = -1
	plate_info = {}
	knowledge_info = []
	craft = {}
	_follow_pending.clear()
	_era_seen = -1
	_jump_progress_serial = -1
	curated_booting = false
	boot_status = ""
	reset_interaction_state()
	_interrupt_seen = -1.0
	_attention_sent = -1
	_overrides_sent = ""
	if news_feed:
		news_feed.reset()
	if ledger_panel and UiMotion.is_shown(ledger_panel):
		ledger_panel.toggle()
	if commit_panel and commit_panel.visible:
		commit_panel.close()
	if start_picker and start_picker.visible:
		start_picker.close()
	if society_view:
		society_view.clear()
	if journey:
		journey.stop()
	if name_dialog and name_dialog.is_open:
		name_dialog._close()   # it asked about the planet before
	if region_view:
		region_view.forget()
	if ui:
		ui.visible = not interface_hidden
		ui.hardships.reset()
		ui.get_node("Ripple").reset()
		set_overlay(0)
		ui.part2.forget_wars()
		ui.part2.reset_readings()
		ui.shell.reset()
		ui.hide_interrupt()   # why time stopped in the world before


func set_params(params: Dictionary) -> void:
	last_edit_ms = Time.get_ticks_msec()
	_guard_safe_point()
	sim.set_params(params)


func set_speed(index: int) -> void:
	if in_ages():
		return
	if jumping():
		if ui:
			ui.flash("A generation is passing. Pause to stop it where it is.")
		return
	if locked() and index > max_speed_index() and ui:
		if observing():
			ui.flash("Live time runs at up to %s. Jump lets 10, 30 or 100 years pass at once." % state["speed_names"][max_speed_index()])
		elif play_mode() == MODE_CHRONICLES:
			ui.flash("Chronicles runs at up to %s. A skip of 30 years is earned: see Generations." % state["speed_names"][max_speed_index()])
		elif play_mode() == MODE_SANDBOX:
			ui.flash("Sandbox runs at up to %s. Use Time Jump to move decades forward." % state["speed_names"][max_speed_index()])
	sim.set_speed(clampi(index, 0, max_speed_index()))


# The fastest speed now: Part 2 has its own speeds, a season to 30 years a second.
func max_speed_index() -> int:
	return int(state.get("max_speed_index", SimCore.speed_names().size() - 1))


# Part 2: run at top speed until a notification is eligible to pause.
func run_to_event() -> void:
	if not locked():
		return
	playtest.note("ask", "run to the next event")
	sim.run_to_event()


# Set the player's pause preferences before time can advance in Part 2.
func _sync_attention() -> void:
	var level := stop_level()
	# The core starts a new world's people with its own level, so what it holds is compared too.
	var held := int(state.get("society", {}).get("attention", level))
	if level != _attention_sent or (locked() and held != level):
		_attention_sent = level
		sim.set_attention(level)
	var ov: Dictionary = Game.settings.get("news_overrides", {}).duplicate()
	if observing():   # what asks the player to act is told in the news, and stops no one who only watches
		for k in WATCHING_QUIET:
			ov.get_or_add(k, 2)
	var ov_key := str(ov)
	if ov_key != _overrides_sent:
		_overrides_sent = ov_key
		sim.set_news_override(-1, 0)
		for k in ov:
			sim.set_news_override(int(k), int(ov[k]))


# The stretches of years let run since this world was opened, for catching up on them: [from, to], the
# newest last. Not saved. A run shorter than a year goes on into the next one.
var runs: Array = []
var _run_from := -1.0
var _still_at := -1.0   # the year time last stood at
const RUNS_KEPT := 3


func _sync_runs() -> void:
	if not locked():
		return
	var now := float(state.get("era_years", 0.0))
	if now < _run_from:
		_run_from = -1.0   # another world
	if not state.get("paused", false):
		if _run_from < 0.0:
			_run_from = _still_at if _still_at >= 0.0 and _still_at <= now else now
		return
	_still_at = now
	if _run_from >= 0.0 and now - _run_from >= 1.0:
		runs.append([_run_from, now])
		if runs.size() > RUNS_KEPT:
			runs.pop_front()
		_run_from = -1.0


# What may stop time (sim/society.h, Attention). A world that is not managed stops for nothing unless
# the watcher chooses it.
func stop_level() -> int:
	if managing():
		return int(Game.settings.get("attention", Game.ATTENTION_DEFAULT))
	return Game.WATCH_STOP_LEVELS[clampi(int(Game.settings.get("watch_stops", 0)), 0, Game.WATCH_STOP_LEVELS.size() - 1)]


# What stopped time: the bar's icon and a pin where it happened (TimeNote has the words).
func _sync_interrupt() -> void:
	var it: Dictionary = state.get("society", {}).get("interrupt", {})
	var years: float = it.get("years", -1.0)
	if years < 0.0 or years == _interrupt_seen:
		return
	_interrupt_seen = years
	if ui and not (journey and journey.playing):
		ui.on_interrupt(it)


# `why`: for time stopped on the player's behalf, in words they can read beside the play button.
func set_paused(paused: bool, why := "") -> void:
	if not paused:
		pause_why = ""
	elif not state.get("paused", false):
		pause_why = why
	if playtest:
		playtest.asked_pause(paused)
	sim.set_paused(paused)


func toggle_pause() -> void:
	if in_ages():
		ui.flash("Time stands still until you let it go on.")
		return
	# A generation passing keeps the clock until it ends; the pause key stops it where it is.
	if jumping():
		stop_generation_jump()
		return
	if state.get("paused", false) and ui:
		ui.hide_interrupt()
	set_paused(not state.get("paused", false))


# The planet's fate: at the first warning sign of a runaway the core saves a
# last safe point (SimRunner.keep_safe_point), so there is always somewhere to
# go back to; the alarm and the point of no return pause the game and say so.
func _sync_fate() -> void:
	var f: Dictionary = state.get("fate", {})
	var stage: int = f.get("stage", 0)
	if _fate_seen < 0:
		_fate_seen = stage  # a new or loaded planet: what it already shows is no news
		return
	if stage > _fate_seen:
		if stage >= 3:
			set_paused(true)
		if ui:
			ui.on_fate_stage(f, stage, _fate_seen == 0)
	_fate_seen = stage


# The moon: shown once the core has one; the impact plays when it forms
# during play (a loaded planet's moon is simply there).
func _sync_moon() -> void:
	var f: Dictionary = state.get("fate", {})
	var has: bool = f.get("has_moon", false)
	moon_view.set_moon(has, f.get("moon_mass", 0.0), f.get("moon_distance", 60.0))
	var was := _moon_known
	_moon_known = 1 if has else 0
	if was == 0 and has:
		if not moon_view.playing():  # made by a script: the collision still shows
			moon_view.play_impact(_moon_strike, f["moon_mass"], f["moon_distance"], sim.design_moon(f["moon_mass"], f["moon_distance"]))
			_watch_moon()


# From above the orbit and far enough out to watch the disc gather into a moon, with the day
# side in sight.
func _watch_moon() -> void:
	var from := _moon_strike.rotated(Vector3.UP, 0.6) + Vector3.UP * 0.9 + globe.sun_dir_shown * 1.1
	rig.focus_on(from.normalized() if from.length() > 0.3 else _moon_strike, 4.6)


# The giant impact: the small planet comes in, and the act reaches the
# simulation as it touches.
func make_moon(where: Vector3, mass: float, distance: float) -> void:
	_moon_strike = where
	moon_view.strike(where, mass, distance, sim.design_moon(mass, distance), func():
		sim.moon_impact(where, mass, distance)
		last_edit_ms = Time.get_ticks_msec())
	_watch_moon()


func _save_safe_point() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	sim.save_to_file(Game.slot_absolute_path(Game.SAFE_SLOT), "Last safe point", Game.now_text(), "")
	_safe_ours = true


# A big change (a setting, an act) can tip a planet from calm to lost within
# a tick or two, too fast for a warning sign to save anything. So while the
# planet is calm, the change first saves the safe point (at most every 8 s).
# The core handles saves before commands, so it holds the planet before it.
func _guard_safe_point() -> void:
	if int(state.get("fate", {}).get("stage", 0)) != 0 or not state.get("has_planet", false) or state.get("busy", false):
		return
	var now := Time.get_ticks_msec()
	if now - _safe_ms < 8000:
		return
	_safe_ms = now
	_save_safe_point()


func has_safe_point() -> bool:
	return (_safe_ours or bool(state.get("safe_point", false))) and FileAccess.file_exists(Game.slot_path(Game.SAFE_SLOT))


# Back to the moment the first warning sign appeared, paused, so the player
# can act before time runs on.
func revert_to_safe_point() -> void:
	if not has_safe_point():
		if ui:
			ui.flash("No safe point yet")
		return
	load_slot(Game.SAFE_SLOT, true)
	if ui:
		ui.flash("Back at the last safe point, paused")


# --- Part 2: from worldbuilding to intelligent life (sprint 5) ------------------------

func locked() -> bool:
	return state.get("locked", false)


# Between the world's making and the first people: time goes from chapter to chapter (LifeJourney).
func in_ages() -> bool:
	return state.has("journey")


# The world is handed to the ages of life: it is kept as it is in "Before the age of life", and
# the journey (scripts/life) goes through its chapters to the first people. The runner writes
# saves before it applies commands, so the save holds the world before any of it.
func begin_age_of_life() -> void:
	if locked() or in_ages() or not state.get("has_planet", false) or state.get("busy", false):
		return
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	sim.save_to_file(Game.slot_absolute_path(Game.BEFORE_LIFE_SLOT), "Before the age of life", Game.now_text(), "")
	_sync_attention()
	sim.begin_ages()
	journey.begin()


# Sandbox and Chronicles: the moment the people emerged, before the player chose how to go on.
# Loaded, it offers the choice again, so the same world can be played either way.
func save_emergence() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	sim.save_to_file(Game.slot_absolute_path(Game.EMERGENCE_SLOT), "The first tool users", Game.now_text(), "")


func has_before_life_save() -> bool:
	return FileAccess.file_exists(Game.slot_path(Game.BEFORE_LIFE_SLOT))


# Back to the designed world, before the commit, to begin again.
func return_to_worldbuilding() -> void:
	if not has_before_life_save():
		if ui:
			ui.flash("No \"Before the age of life\" save yet")
		return
	load_slot(Game.BEFORE_LIFE_SLOT, true)
	if ui:
		ui.flash("Before the age of life, paused")


# The era as the snapshots show it: 0 worldbuilding, 1 the first people and after, 2 the ages of
# life between. A planet loaded in the ages goes on where it was left; one loaded in Part 2 starts
# there, with its ages to look back on.
func _sync_era() -> void:
	if curated_booting:
		return
	var era := 1 if locked() else (2 if in_ages() else 0)
	var was := _era_seen
	_era_seen = era
	if era == 2 and was != 2 and journey.mode == LifeJourney.IDLE:
		journey.resume()
	if era != 1:
		return
	if was != 1:
		_overrides_sent = ""   # the new people's news has none of the player's choices yet
		# Entering Part 2, by a commit or a load: whatever stopped time
		# before (a loaded game's last banner) is history, not news.
		_interrupt_seen = float(state.get("society", {}).get("interrupt", {}).get("years", -1.0))
		region_view.build(state)
	else:
		region_view.build(state)  # the known land grew: the patch follows it
	_sync_attention()
	_sync_interrupt()
	if was == -1 and ui:
		ui.on_part2_started()
		_offer_mode_after_load.call_deferred()


# A game opened in Part 2: the emergence save asks for the name and the mode again.
func _offer_mode_after_load() -> void:
	if not locked() or name_dialog.is_open or journey.playing:
		return
	if String(state.get("species", {}).get("name", "")) == "":
		name_dialog.open()


# The journey ends over the first people's land: their name, and how the player goes on with them.
func meet_people(again := false) -> void:
	if ui:
		ui.visible = not interface_hidden
		ui.on_part2_started()
	if not region_view.close:
		come_down(true)
	if String(state.get("species", {}).get("name", "")) == "":
		name_dialog.open(name_dialog._name if again else "")


# Towns and Cities: rename what the pointer is on (a place, a volcano or a fault, else the
# region of the land under it), in the age of life.
func rename_under_pointer() -> void:
	if not locked() or name_dialog.is_open or society_view == null:
		return
	var t: Dictionary = society_view.rename_target(get_viewport().get_mouse_position())
	if t.is_empty():
		ui.flash("Point at a place, a volcano, a fault or the land to rename it")
		return
	rename_thing(t)


# Opens the rename dialog for a target {kind, id, where, name, what} (SocietyView.rename_target).
func rename_thing(t: Dictionary) -> void:
	if not locked() or name_dialog.is_open:
		return
	name_dialog.open_rename(String(t["what"]), String(t["name"]), func(text: String):
		sim.rename(int(t["kind"]), int(t.get("id", -1)), t.get("where", Vector3.UP), text))


func open_naming() -> void:
	if locked() and not name_dialog.is_open:
		name_dialog.open()


func _on_named(species_name: String) -> void:
	if ui:
		ui.flash(Controls.text("{pause} lets time run"))


# G: out to see the whole planet from over the land, and from out there back to the view it left. Where the
# planet was turned meanwhile, down to the land now in the middle. Pressed on the way, it turns round.
func toggle_region_view() -> void:
	if not locked():
		return
	if is_thematic():
		var cur_d := view_dist()
		var regional_d := rig.thematic_min_dist
		if cur_d <= maxf(regional_d * 1.4, 0.35):
			travel.forget()
			if flat_map_active():
				flat_map.fly_to(view_target_dir(), GameShell.PLANET)
			else:
				rig.fly_to(rig.target, GameShell.PLANET)
			ui.flash(Controls.text("Whole planet map · {toggle_close_up} returns to regional scale"))
		else:
			var at := view_target_dir()
			if not sim.knows_place(at):
				at = sim.nearest_known_place(at)
			if flat_map_active():
				flat_map.fly_to(at, regional_d)
			else:
				rig.fly_to(at, regional_d)
			ui.flash("Regional thematic view")
		return
	if rig.destination_dist() < RegionView.NEAR_TOP:
		if not (rig.flying() and not _planet_from.is_empty()):   # turned round on the way down: the view it was going back to
			_planet_from = ui.shell.pose()
			_planet_from["planet"] = int(state.get("planet_serial", -1))
		travel.forget()
		rig.fly_to(rig.target, PLANET_DIST)
		ui.flash(Controls.text("The whole planet. {toggle_close_up} goes back to the view you left."))
		return
	var from := _planet_from
	_planet_from = {}
	if not from.is_empty() and int(from["planet"]) == int(state.get("planet_serial", -1)) and rig.destination().angle_to(from["at"]) < 0.02:
		_planet_from = from
		ui.shell.restore_pose(from)
		ui.flash("Back to the view you left")
	elif come_down(false):
		ui.flash("Down to the land" if rig.destination().angle_to(rig.target) < 0.02 else "Down to the nearest land your people know")


# Sandbox and Chronicles (sim/modes.h PlayMode).
const MODE_SANDBOX := 1
const MODE_CHRONICLES := 2


var _planet_from := {}       # the view G left for the planet (GameShell.pose), and which planet

const PLANET_DIST := 0.75   # the planet view G flies out to (globe radii above the ground)
const LAND_DIST := 0.075    # the view of the land a flight comes down to


# Down to the land looked at (known or not), or the nearest known land when the view is
# over open sea, by a flight or, `instant`, a cut. Returns false before the land is known.
func come_down(instant := false, at := Vector3.ZERO) -> bool:
	if not locked() or not region_view.build(state):
		return false
	var to := at
	if to == Vector3.ZERO:
		to = rig.target if region_view.terrain_at(rig.target) else sim.nearest_known_place(rig.target)
	if instant:
		rig.frame(to, LAND_DIST, rig.heading)
		region_view.ensure_ready_sync()
	else:
		rig.fly_to(to, LAND_DIST)
	return true


func toggle_history() -> void:
	if not interface_hidden:
		history_panel.toggle()


func toggle_atlas() -> void:
	if interface_hidden or not locked() or ui == null or ui.shell == null:
		return
	if ui.shell.showing() == "atlas":
		ui.shell.back()
		return
	# Preserve the player's current settlement or people context when entering the Atlas.
	var cur: String = ui.shell.showing()
	var about: Dictionary = ui.shell.about()
	if cur == "place" and int(about.get("group", -1)) >= 0:
		ui.shell.open_atlas("settlement", int(about["group"]), "push")
	elif cur == "people" and int(about.get("people", -1)) >= 0:
		ui.shell.open_atlas("people", int(about["people"]), "push")
	else:
		ui.shell.open_atlas("", -1, "push")


# Sprint 8: opens the record at an entry and what it traces back to (an old
# village site's story, back to the flood and what caused it).
func show_record_chain(record_id: int) -> void:
	if not interface_hidden:
		history_panel.show_chain(record_id)


# From the Chronicle or the record to what an entry is about: its place, or else its people, with the
# entry and what led to it open beside it. Only the view moves; the world goes on from where it is.
func visit_moment(e: Dictionary) -> void:
	if e.get("has_place", false):
		travel.to_record(e)
	elif int(e.get("people", -1)) >= 0:
		ui.shell.open("people", {"people": int(e["people"])}, "push")
	show_record_chain(int(e["id"]))


# Closes what lies over the map and the workspace (the ledger, the help); false if neither was open.
func close_open_panel() -> bool:
	# (Shown, not visible: a panel stays visible while it fades out.)
	if ledger_panel and UiMotion.is_shown(ledger_panel):
		ledger_panel.toggle()
		return true
	if ui and ui.help_shown():
		ui.toggle_help()
		return true
	return false


func toggle_chronicles() -> void:
	if not interface_hidden:
		chronicles_panel.toggle()


static func is_weather(tool: int) -> bool:
	return tool >= 0 and tool < WEATHER_SLOTS.size() and WEATHER_SLOTS[tool] >= 0


# Powers That Grow: a spring, a pass, plague or blight.
static func is_power(tool: int) -> bool:
	return tool >= SPRING_TOOL and tool <= SPREAD_TOOL


static var _weather_rules: Array = []


static func weather_rule(tool: int) -> Dictionary:
	if _weather_rules.is_empty():
		_weather_rules = SimCore.society_rules().tools
	return _weather_rules[WEATHER_SLOTS[tool]]


func tool_cost(tool: int) -> float:
	if free_play():
		return 0.0
	var rules: Dictionary = SimCore.society_rules()
	if tool == RIVER_TOOL:
		return float(rules["river"]["cost"])
	if tool == REVEAL_TOOL:
		return float(rules["ground"]["reveal_cost"])
	if tool == EASE_TOOL:
		var ep: Dictionary = state.get("ease_preview", {})
		if weather_tool == EASE_TOOL and ep.get("valid", false):
			return float(ep.get("cost", 0.0))
		return float(SimCore.plate_rules()["ease_fault_cost"]) * 0.5
	if tool == SHAPE_TOOL:
		var sp: Dictionary = state.get("shape_preview", {})
		if weather_tool == SHAPE_TOOL and sp.get("valid", false):
			return float(sp.get("cost", 0.0))
		return shape_cost_estimate(float(rules["ground"]["min_step_m"]))
	# Powers That Grow: a price grows with the people a power touches. The
	# preview has the real one; the list of powers shows the base (over an empty land).
	if is_power(tool):
		var pp: Dictionary = state.get("power_preview", {})
		if weather_tool == tool and pp.get("armed", false) and pp.get("valid", false):
			return float(pp.get("cost", 0.0))
		return float(rules["powers"][["spring_cost", "pass_cost", "plague_cost", "blight_cost", "spread_cost"][tool - SPRING_TOOL]])
	var extra := float(rules["turn_cost"]) if tool == weather_tool and wind_turn != 0 else 0.0
	var wp: Dictionary = state.get("preview", {})
	if tool == weather_tool and wp.get("valid", false) and int(wp.get("tool", -1)) == tool and int(wp.get("turn", 0)) == wind_turn:
		return float(wp.get("cost", 0.0))
	return float(rules["tools"][WEATHER_SLOTS[tool]]["cost"]) + extra


# A stroke's cost on flat land, from the grid's district area (the preview has the real one).
func shape_cost_estimate(step_m: float) -> float:
	var g: Dictionary = SimCore.society_rules()["ground"]
	var cells: int = maxi(1, int(state.get("cell_count", 655362)))
	var r_km: float = state.get("params", {}).get("radius_km", 6371.0)
	var area := 4.0 * PI * r_km * r_km / float(cells)
	return area * step_m * (1.0 + 6.0 * float(g["ring_share"])) / float(g["km2m_per_mana"])


static func tool_name(tool: int) -> String:
	if tool == RIVER_TOOL:
		return "Move a river"
	if tool == SHAPE_TOOL:
		return "Shape the land"
	if tool == REVEAL_TOOL:
		return "Lay bare salt"
	if tool == EASE_TOOL:
		return "Ease the ground"
	if is_power(tool):
		return POWER_NAMES[tool - SPRING_TOOL] if tool != PASS_TOOL else "Open or close a pass"
	return String(weather_rule(tool).name)


# Sprint 10: the land brush's direction (X) and depth ([ and ]).
func set_shape(raise: bool, step_m: float) -> void:
	shape_raise = raise
	var steps := shape_steps()
	shape_step = clampf(step_m, steps[0], steps[-1])
	sim.set_shape_preview(shape_raise, shape_step, shape_rings())
	_preview_tool_sent = -2  # the preview again, now
	if ui:
		ui.on_rain_changed()


# Powers That Grow: the pass tool opens (a rockfall cleared) or closes (one brought down); X flips it.
func set_pass_open(open: bool) -> void:
	pass_open = open
	if weather_tool == PASS_TOOL:
		sim.set_shape_preview(pass_open, shape_step)
		_preview_tool_sent = -2
	if ui:
		ui.on_rain_changed()
		ui.flash(Controls.text(("Opens a pass" if pass_open else "Closes a pass") + " · {tool_flip} flips it"))


# Living Resources: the spread lets in a wild plant or a wild herd; X flips which.
func set_spread_plant(plant: bool) -> void:
	spread_plant = plant
	if weather_tool == SPREAD_TOOL:
		sim.set_shape_preview(spread_plant, shape_step)  # the core's preview reads "raise" as a plant
		_preview_tool_sent = -2
	if ui:
		ui.on_rain_changed()
		ui.flash(Controls.text(("A wild plant" if spread_plant else "A wild herd") + " · {tool_flip} flips it"))


func shape_step_by(delta: int) -> void:
	var steps := shape_steps()
	var i := steps.find(shape_step)
	if i < 0:
		i = 2
	set_shape(shape_raise, steps[clampi(i + delta, 0, steps.size() - 1)])


func shape_steps() -> Array:
	return BROAD_STEPS if mode_rules().get("broad_land", false) else SHAPE_STEPS


# Sandbox: how many rings beyond the first a stroke reaches (set apart from its height).
func shape_rings() -> int:
	return shape_reach if mode_rules().get("broad_land", false) else 0


func shape_reach_by(delta: int) -> void:
	if not mode_rules().get("broad_land", false):
		return
	var i := BROAD_REACH.find(shape_reach)
	shape_reach = BROAD_REACH[clampi((i if i >= 0 else 0) + delta, 0, BROAD_REACH.size() - 1)]
	sim.set_shape_preview(shape_raise, shape_step, shape_rings())
	_preview_tool_sent = -2
	if ui:
		ui.on_rain_changed()


# --- Sandbox and Chronicles -------------------------------------------------------------------

# The rules of the mode the world is played in (the core enforces them; the interface follows).
func mode_rules() -> Dictionary:
	return state.get("society", {}).get("rules", {})


func play_mode() -> int:
	return int(state.get("society", {}).get("mode", 0))


# Sandbox: nothing is paid for, so nothing is out of reach for want of Mana or Acumen.
func free_play() -> bool:
	return locked() and not bool(mode_rules().get("pays", true))


# --- Watching (Simulation First, January 1, 2027) -----------------------------------------------

const WATCHING_QUIET := [0, 3, 9, 15]   # Game.PAUSE_EVENTS: food and raid warnings, Mana, signs under the ground


# The management layer that Simulation First retired is brought back by a setting (Options), whole: every gate
# on it asks here or can_shape. The simulation underneath is the same either way.
func managing() -> bool:
	return bool(Game.settings.get("management", false))


# A world that is watched: Chronicles, with that layer away.
func observing() -> bool:
	return locked() and not managing() and not sandbox_world()


# A world that was made a Sandbox (every new world is Chronicles).
func sandbox_world() -> bool:
	return locked() and play_mode() == MODE_SANDBOX


# A watcher's experimental tools (rain, rivers, land, what it holds), free. How they belong in watching is
# undecided, so they are opened by hand, are marked while open and close with the world.
var experimenting := false


func set_experimenting(on: bool) -> void:
	experimenting = on and observing()
	if playtest:
		playtest.sync_core()
	if experimenting:
		return
	set_tool(-1)
	if ui and ui.shell:
		ui.shell.show_powers(false)


# Whether the player may change the land and its weather once people live on it: freely in Sandbox or with
# the experimental tools open, for Mana under management.
func can_shape() -> bool:
	return managing() or free_play()


# Whether a panel of the age of life (Part2Hud.PANELS) may be opened now. A Flame carried in an older save can
# always be seen, and ended: while it burns no years can be let pass.
func panel_open_to_player(id: String) -> bool:
	match id:
		"flame":
			return managing() or bool(state.get("society", {}).get("flame", {}).get("active", false))
		"acumen", "promises", "bowl":
			return managing()
		"powers", "power", "weather":
			return can_shape()
	return true


func jumping() -> bool:
	return bool(state.get("society", {}).get("jump", {}).get("running", false))


func take_generation_jump(years := 0.0) -> void:
	var j: Dictionary = state.get("society", {}).get("jump", {})
	if not j.get("can", false):
		if ui:
			ui.flash(String(j.get("why", "")) if String(j.get("why", "")) != "" else String(j.get("qualification", "")))
		return
	set_tool(-1)
	sim.generation_jump(true, years)


func stop_generation_jump() -> void:
	if jumping():
		sim.generation_jump(false)


# Turns the view to a place where the people live (a problem, a challenge): its settlement, or its country.
func show_problem(direction: Vector3) -> void:
	travel.to(direction)


# Turns the view to a place on the planet (from the history), at a distance
# from the planet's centre.
func show_place(direction: Vector3, distance: float) -> void:
	if flat_map_active():
		flat_map.fly_to(direction, maxf(distance - 1.0, rig.thematic_min_dist))
	else:
		rig.focus_on(direction, distance)


# Fit both ends of a pinned weather transfer beside the workspace.
# Keep the compass steady while the player compares winds.
func frame_weather(source: Vector3, downwind: Vector3) -> void:
	# The narrower the map beside the workspace, the farther back both ends show.
	var clear := clampf((ui.shell.size.x - GameShell.WIDTH) / maxf(ui.shell.size.y, 1.0), 0.7, 1.4)
	travel.over(source.slerp(downwind, 0.5).normalized(), clampf(source.angle_to(downwind) * 2.6 / clear, CameraRig.MIN_DIST, 0.14))   # farther, and the close-up land and its rivers go


# Fits a family's places beside the workspace, which lists its branches.
func frame_family(mid: Vector3, radius: float) -> void:
	travel.over(mid, clampf(maxf(radius * 3.65, 0.009), CameraRig.MIN_DIST, 0.14))


# Arms weather to answer one community's trouble: the forecast says what it does for them wherever it is aimed.
func choose_weather(tool: int, for_group: int) -> void:
	set_tool(tool)
	if weather_tool == tool:
		weather_for = for_group
		ui.on_rain_changed()


# A pinned forecast pauses time so the player can inspect both ends of the
# transfer and change the wind before deciding whether to pay.
func aim_weather(tool: int, direction: Vector3, for_group := -1) -> void:
	if not locked() or not is_weather(tool) or direction == Vector3.ZERO:
		return
	if weather_tool != tool:
		set_tool(tool)
	if weather_tool != tool:
		return
	set_paused(true, "you are aiming the weather")
	if for_group >= 0:
		weather_for = for_group
	weather_target = direction.normalized()
	_frame_weather = true
	_preview_tool_sent = -2
	travel.over(weather_target)
	_update_cursor()
	ui.on_rain_changed()


func forecast_ready(pv: Dictionary) -> bool:
	return weather_target != Vector3.ZERO and pv.get("valid", false) and pv.get("tool", -1) == weather_tool and (
		pv.get("turn", 0) == wind_turn and weather_target.angle_to(pv.direction) < 0.00001)


func cast_pinned_weather() -> void:
	if forecast_ready(state.get("preview", {})):
		_cast_weather(weather_target)


func set_wind_turn(turn: int) -> void:
	if not is_weather(weather_tool) or turn < -1 or turn > 1:
		return
	var rules: Dictionary = SimCore.society_rules()
	if turn != 0 and not free_play() and state.society.mana < rules.tools[WEATHER_SLOTS[weather_tool]].cost + rules.turn_cost:
		ui.flash("Turning the wind costs %d extra mana" % rules.turn_cost)
		return
	wind_turn = turn
	_frame_weather = weather_target != Vector3.ZERO
	_preview_tool_sent = -2
	ui.on_rain_changed()


# Arm a dock tool, or clear the current selection (-1).
func set_tool(tool: int) -> void:
	if tool >= 0 and not locked():
		return
	if tool >= 0 and not can_shape():
		if ui:
			ui.flash("This world is watched. A Sandbox world can be changed.")
		return
	weather_target = Vector3.ZERO
	weather_for = -1
	_frame_weather = false
	wind_turn = 0
	if tool >= 0 and float(state.get("society", {}).get("mana", 0.0)) < tool_cost(tool):
		if ui:
			ui.flash("Not enough mana: %s costs %s" % [tool_name(tool), Part2Hud.mana_price(tool_cost(tool))])
		tool = -1
	weather_tool = tool
	if tool == SHAPE_TOOL:
		sim.set_shape_preview(shape_raise, shape_step, shape_rings())
	elif tool == PASS_TOOL:
		sim.set_shape_preview(pass_open, shape_step)  # the core's preview reads "raise" as open
	elif tool == SPREAD_TOOL:
		sim.set_shape_preview(spread_plant, shape_step)
	if tool < 0:
		sim.set_tool_preview(-1, Vector3.UP)
		_preview_tool_sent = -1
	elif ui:
		ui.hide_interrupt()  # the view is needed to aim
	if ui:
		ui.on_rain_changed()


# What the armed tool would do at the pointer, before it is paid for: the
# core's preview (place, reach, length, cost and each group's harvest).
func tool_preview_text() -> String:
	if weather_tool < 0:
		return ""
	if weather_tool == RIVER_TOOL:
		return river_preview_text()
	if weather_tool == EASE_TOOL:
		return String(state.get("ease_preview", {}).get("summary", ""))
	if is_power(weather_tool):
		var pp: Dictionary = state.get("power_preview", {})
		if not pp.get("armed", false) or rain_hover == Vector3.ZERO:
			return tool_name(weather_tool) + ". Point at the land."
		return String(pp.get("summary", "")) if pp.get("valid", false) else "Not here: " + String(pp.get("reason", ""))
	if not is_weather(weather_tool):
		return ""
	var t: Dictionary = weather_rule(weather_tool)
	var months := int(round(float(t["years"]) * 12.0))
	var head := ""
	if weather_tool > EASE_TOOL:
		head = "%s: %d mana. %d months within %d km, %+.1f°C at the centre. " % [
			t.name, int(tool_cost(weather_tool)), months, t.radius_km, t.warm_c]
		head += "Up to %d mm more rain. Drier downwind." % t.rain_mm if t.rain_mm > 0 else "Less rain here, more downwind."
		# Powers That Grow: weather over years.
		if float(t.hold_share) < 0.0:
			head = "%s: %d mana. Ten years with up to %d%% more rain within %d km; drier downwind." % [
				t.name, int(tool_cost(weather_tool)), roundi(-float(t.hold_share) * 100.0), t.radius_km]
		elif weather_tool >= 9 and float(t.hold_share) > 0.0:
			head = "%s: %d mana. Ten years with up to %d%% of the rain held back within %d km; wetter downwind." % [
				t.name, int(tool_cost(weather_tool)), roundi(float(t.hold_share) * 100.0), t.radius_km]
		elif weather_tool >= 9:
			head = "%s: %d mana. Ten years up to %+.1f°C within %d km." % [t.name, int(tool_cost(weather_tool)), t.warm_c, t.radius_km]
	elif weather_tool == 0:
		head = "Rain: %d mana. %d months of rain, up to %d mm more at the centre, nothing past %d km; the air downwind gets drier." % [
			int(tool_cost(weather_tool)), months, int(t["rain_mm"]), int(t["radius_km"])]
	else:
		head = "Clear skies: %d mana. %d months with up to %d%% of the rain held back and sunnier days, nothing past %d km; the rain held back falls downwind." % [
			int(tool_cost(weather_tool)), months, int(round(float(t["hold_share"]) * 100.0)), int(t["radius_km"])]
	var pv: Dictionary = state.get("preview", {})
	if rain_hover == Vector3.ZERO or not pv.get("valid", false) or pv.get("tool", -1) != weather_tool:
		return head + " Point at the land."
	var lines: Array = [head, "Here: " + String(pv.get("summary", ""))]
	var shown := 0
	for fx in pv.get("effects", []):
		if shown >= 4:
			break
		var before: float = fx["before"]
		var after: float = fx["after"]
		if absf(after - before) < 0.01 and absf(float(fx["food_after"]) - float(fx["food_before"])) < 0.01:
			continue
		shown += 1
		var food_before: float = fx["food_before"]
		var food_after: float = fx["food_after"]
		var verdict := ""
		if food_before < 0.95 and food_after >= 0.95:
			verdict = " Enough to keep hunger away."
		elif food_after < 0.95:
			verdict = " Not enough on its own: hunger still ahead."
		lines.append("%s%s (%s people): harvest %d%% → %d%% of normal, food for %s → %s ahead%s.%s" % [
			"Downwind, " if fx["downwind"] else "",
			Game.sentence(String(fx["place"])) if not fx["downwind"] else String(fx["place"]),
			Part2Hud.num(fx["people"]), int(round(before * 100.0)), int(round(after * 100.0)),
			Part2Hud.months(food_before), Part2Hud.months(food_after),
			" (the river would flood)" if fx["floods"] else "", verdict])
	return "\n".join(lines)


# What moving the river would do (sprint 7), from the core's plan.
func river_preview_text() -> String:
	var r: Dictionary = SimCore.society_rules()["river"]
	var head := "Move a river: %d mana. Point at land beside a river (at most %d cells, about %d km, from its bed): it breaks out there, runs through that land, then down the slope. It can cut a rise of %d m, not a range. Bright blue on the land: its new course; orange dashes: the bed that dries." % [
		int(r["cost"]), int(r["reach_cells"]), int(r["reach_cells"]) * 28, int(r["max_climb_m"])]
	var rp: Dictionary = state.get("river_preview", {})
	if rain_hover == Vector3.ZERO or not rp.get("armed", false):
		return head + " Point at the land."
	if not rp.get("valid", false):
		return head + "
Not here: " + String(rp.get("reason", ""))
	var lines: Array = [head, String(rp.get("summary", ""))]
	var shown := 0
	for fx in rp.get("effects", []):
		if shown >= 4:
			break
		shown += 1
		var before: float = fx["before"]
		var after: float = fx["after"]
		lines.append("%s (%s people): their land would feed %s instead of %s in a normal year." % [
			Game.sentence(String(fx["place"])), Part2Hud.num(fx["people"]), Part2Hud.num(after), Part2Hud.num(before)])
	if not rp.get("affordable", false):
		lines.append("Not enough mana now.")
	return "
".join(lines)


func _cast_tool(screen_pos: Vector2) -> void:
	var dir := pick(screen_pos)
	if dir == Vector3.ZERO or weather_tool < 0:
		return
	var tool := weather_tool
	if tool == SHAPE_TOOL:
		# The brush stays armed: stroke after stroke deepens a cut or builds a rise.
		var sp: Dictionary = state.get("shape_preview", {})
		if not sp.get("valid", false):
			if ui:
				ui.flash("Not here: " + String(sp.get("reason", "")))
			return
		if not sp.get("affordable", false):
			if ui:
				ui.flash("Not enough mana: this stroke costs %s" % Part2Hud.mana_price(float(sp.get("cost", 0.0))))
			return
		sim.shape_land(dir, shape_raise, shape_step, shape_rings())
		return
	if tool == REVEAL_TOOL:
		var vp: Dictionary = state.get("reveal_preview", {})
		if not vp.get("valid", false):
			if ui:
				ui.flash("Can't use this here · " + String(vp.get("reason", "")))
			return
		if not vp.get("affordable", false):
			if ui:
				ui.flash("Not enough mana: laying bare salt costs %d" % int(tool_cost(REVEAL_TOOL)))
			return
		sim.reveal_salt(dir)
		_begin_act("The salt is being laid bare…", "The salt lies open here.")
		set_tool(-1)
		return
	if tool == EASE_TOOL:
		var ep: Dictionary = state.get("ease_preview", {})
		if not ep.get("valid", false):
			if ui:
				ui.flash("Not here: " + String(ep.get("reason", "")))
			return
		if not ep.get("affordable", false):
			if ui:
				ui.flash("Not enough mana: easing %s costs %s" % [String(ep.get("name", "it")), Part2Hud.mana_price(float(ep.get("cost", 0.0)))])
			return
		sim.ease_ground(dir)
		_begin_act("The ground is settling…", "The ground is eased here.")
		set_tool(-1)
		return
	if tool == RIVER_TOOL:
		var rp: Dictionary = state.get("river_preview", {})
		if not rp.get("valid", false):
			if ui:
				ui.flash("Not here: " + String(rp.get("reason", "")))
			return
		sim.move_river(dir)
		_begin_act("The river is breaking out of its bed…", "The river runs here now, and its old bed is dry.")
		set_tool(-1)
		return
	if is_power(tool):
		var pp: Dictionary = state.get("power_preview", {})
		if not pp.get("armed", false) or int(pp.get("tool", -1)) != tool or dir.angle_to(_preview_sent) > 0.01:
			if ui:
				ui.flash("Wait for the preview to appear")
			return
		if not pp.get("valid", false):
			if ui:
				ui.flash("Not here: " + String(pp.get("reason", "")))
			return
		if not pp.get("affordable", false):
			if ui:
				ui.flash("Not enough mana: %s costs %s" % [String(pp.get("name", tool_name(tool))), Part2Hud.mana_price(float(pp.get("cost", 0.0)))])
			return
		sim.use_power(tool, dir, spread_plant if tool == SPREAD_TOOL else pass_open)
		if tool == PASS_TOOL:
			_begin_act("The rock is being cleared…" if pass_open else "The rock is coming down…",
				"The pass is open." if pass_open else "The pass is blocked.")
		elif tool == SPRING_TOOL:
			_begin_act("The water is coming up…", "The spring runs here now.")
		set_tool(-1)
		return
	_cast_weather(dir)


# An act on its way: its words stay up from the click until the simulation has carried it out and the land shows it.
var _act := {}


func _begin_act(under_way: String, landed: String) -> void:
	_act = {"words": under_way, "landed": landed, "before": _act_mark(), "message": state.get("message", ""), "since": Time.get_ticks_msec()}
	ui.flash(under_way)


# What an act changes at once: the mana it costs, the rivers, the ground.
func _act_mark() -> Array:
	var so: Dictionary = state.get("society", {})
	return [so.get("mana", 0.0), so.get("river_moves_made", 0), so.get("land_serial", 0), so.get("record_count", 0)]


func _follow_act() -> void:
	if _act.is_empty():
		return
	var waited: int = Time.get_ticks_msec() - int(_act.since)
	if waited > 12000 or not locked() or state.get("message", "") != _act.message:   # (a message says why it was refused)
		_act = {}
		return
	if _act_mark() != _act.before:
		_act.done = true
	if _act.has("done") and region_view.is_settled() and not society_view.rivers_behind():
		ui.flash(_act.landed)
		_act = {}
	elif waited > int(_act.get("said", 0)) + 1500:
		_act.said = waited
		ui.flash(_act.words)


func _cast_weather(dir: Vector3) -> void:
	var tool := weather_tool
	# Sprint 12 (decision 3): the weather too reaches only the known land.
	var wp: Dictionary = state.get("preview", {})
	if wind_turn != 0 and (wp.get("tool", -1) != tool or wp.get("turn", 0) != wind_turn):
		ui.flash("Wait for the new wind direction to appear")
		return
	if state.society.mana < tool_cost(tool):
		ui.flash("Not enough mana")
		return
	if int(wp.get("tool", -1)) == tool and not wp.get("valid", true) and String(wp.get("reason", "")) != "":
		if ui:
			ui.flash("Not here: " + String(wp.get("reason", "")))
		return
	if weather_target != Vector3.ZERO:
		ui.part2.await_weather(state.society.last_weather, wp if forecast_ready(wp) else {})
	if tool > EASE_TOOL:
		sim.climate(WEATHER_SLOTS[tool], dir, wind_turn)
	elif tool == 0:
		sim.rain(dir, wind_turn)
	else:
		sim.clear_skies(dir, wind_turn)
	set_tool(-1)


# For scripted runs (tests, screenshots): aim the armed tool at a place
# without the pointer; ZERO gives the pointer back.
func set_tool_target(direction: Vector3) -> void:
	_hover_override = direction.normalized() if direction != Vector3.ZERO else Vector3.ZERO
	_preview_asked_ms = 0


# --- Cartography projection & unified screen/sphere transforms ---------------------

func is_thematic() -> bool:
	return globe != null and globe.overlay != 0


func thematic_projection() -> String:
	var p := String(Game.settings.get("thematic_projection", "flat"))
	return p if p in ["flat", "globe"] else "flat"


func should_use_flat_map() -> bool:
	return is_thematic() and thematic_projection() == "flat" and not globe.raw_cells \
		and not Game.forming() and not (journey != null and journey.playing) \
		and not (start_picker != null and start_picker.is_open)


func flat_map_active() -> bool:
	return flat_map != null and flat_map.active


func set_thematic_projection(mode: String) -> void:
	var clean := "globe" if mode == "globe" else "flat"
	if thematic_projection() == clean:
		_sync_cartography_mode()
		return
	Game.set_setting("thematic_projection", clean)
	_sync_cartography_mode()
	if ui and ui.layers:
		ui.layers.sync_projection()


func toggle_map_projection() -> void:
	var next := "globe" if thematic_projection() == "flat" else "flat"
	set_thematic_projection(next)
	if ui:
		if is_thematic():
			ui.flash("Flat 2D map (Equal Earth)" if next == "flat" else "3D thematic globe")
		else:
			ui.flash("Thematic maps will open in %s" % ("2D flat map (Equal Earth)" if next == "flat" else "3D globe"))


func _sync_cartography_mode() -> void:
	if flat_map == null or globe == null:
		return
	var want_flat := should_use_flat_map()
	flat_map.set_active(want_flat, true)
	if world_root != null:
		world_root.visible = not Game.forming() and not want_flat
	if _stars != null:
		_stars.visible = not Game.forming() and not want_flat
	if want_flat:
		if sun_light != null:
			sun_light.visible = false
			sun_light.shadow_enabled = false
		if air != null:
			air.visible = false
		if _land_contact != null:
			_land_contact.visible = false
		if world_env != null and world_env.environment != null:
			world_env.environment.ssao_enabled = false
			world_env.environment.ssil_enabled = false
	elif is_thematic() and rig != null:
		rig._lens_goal = 1.0
		rig.lens = 1.0
		rig._target_dist = maxf(rig._target_dist, rig.thematic_min_dist)
	if society_view != null:
		society_view.apply_view_settings()
	if ui != null and ui.layers != null:
		ui.layers.sync_projection()


# The place on the planet under a screen point (2D Equal Earth map or 3D globe).
func pick(screen_pos: Vector2) -> Vector3:
	if flat_map_active():
		return flat_map.pick(screen_pos)
	return rig.pick(screen_pos)


# Unified screen projection for world overlays (AtlasOverlay, MapMarks, etc.).
func is_point_behind(pos: Vector3) -> bool:
	if flat_map_active():
		return pos.length_squared() < 1e-12
	return rig.behind(pos)


func point_on_screen(pos: Vector3) -> Vector2:
	if flat_map_active():
		return flat_map.project(pos.normalized())
	return rig.screen_point(pos)


func view_target_dir() -> Vector3:
	if flat_map_active():
		return flat_map.target_dir()
	return rig.target


func view_dist() -> float:
	if flat_map_active():
		return flat_map.current_dist()
	return rig.dist


func geological_pulse(kind: int) -> void:
	if locked() or state.get("busy", true):
		return
	hand.abort()
	_guard_safe_point()
	sim.act(kind, Vector3.UP)
	last_edit_ms = Time.get_ticks_msec()


# A body thrown at the planet (SimCore.shape, "impact"): it comes in first,
# and the act reaches the simulation as it lands.
func throw_impactor(where: Vector3, order: Dictionary) -> void:
	var o := order.duplicate()
	o["at"] = where
	var plan: Dictionary = sim.plan_impact(o)
	var rule := hand.age_rule("impact")
	if not rule.is_empty() and int(plan["severity"]) > int(rule["limit"]):
		ui.flash(rule["text"])   # said before it falls, not after
		return
	event_view.launch_impact(where, o, plan, func():
		sim.shape("impact", o)
		last_edit_ms = Time.get_ticks_msec())


# The knowledge layer's picture, while it is showing: fetched again when a place
# takes the knowledge up (the count of places changes) or the choice does.
func _sync_knowledge(force := false) -> void:
	if globe.overlay != Globe.KNOWLEDGE:
		return
	knowledge_info = sim.knowledge_info()
	var k := clampi(knowledge_shown, 0, maxi(knowledge_info.size() - 1, 0))
	if knowledge_info.is_empty():
		return
	var info: Dictionary = knowledge_info[k]
	var key := "%d:%d" % [k, int(info.get("places", 0))]
	if key == _knowledge_key and not force:
		return
	_knowledge_key = key
	var bytes: PackedByteArray = sim.knowledge_map(k, KNOWLEDGE_MAP_SIZE.x, KNOWLEDGE_MAP_SIZE.y)
	if bytes.is_empty():
		return
	var image := Image.create_from_data(KNOWLEDGE_MAP_SIZE.x, KNOWLEDGE_MAP_SIZE.y, false, Image.FORMAT_RGBA8, bytes)
	var first := float(info.get("first_years", 0.0))
	var now := maxf(float(info.get("latest_years", first)), first + 1.0)
	globe.set_knowledge(ImageTexture.create_from_image(image), first, now, knowledge_step(now - first))
	if ui:
		ui.on_overlay_changed(Globe.KNOWLEDGE)


# A Ledger for a Growing World: the society view's picture. A worker builds it from the
# held snapshot (sim/ledger.h); the main thread uploads it when it is done. Rebuilt once a
# year of the society's time (and when the view changes), never more often than SOCIETY_MIN_MS.
func _sync_society() -> void:
	if _society_task >= 0:
		if not WorkerThreadPool.is_task_completed(_society_task):
			return
		WorkerThreadPool.wait_for_task_completion(_society_task)
		_society_task = -1
		_prof_worker("society_build_worker", _society_worker_us)
		if _society_task_gen == _planet_gen and _society_bytes.size() == SOCIETY_MAP_SIZE.x * SOCIETY_MAP_SIZE.y * 4 and Globe.is_society(globe.overlay):
			var tu := Time.get_ticks_usec()
			var image := Image.create_from_data(SOCIETY_MAP_SIZE.x, SOCIETY_MAP_SIZE.y, false, Image.FORMAT_RGBA8, _society_bytes)
			if _society_tex == null:
				_society_tex = ImageTexture.create_from_image(image)
			else:
				_society_tex.update(image)
			globe.set_society(_society_tex, _society_view_built)
			_prof("society_upload", tu)
		_society_bytes = PackedByteArray()
	if not Globe.is_society(globe.overlay) or not locked():
		return
	var so: Dictionary = state.get("society", {})
	var view := globe.overlay - Globe.SOCIETY
	var key := "%d:%d:%d" % [view, int(so.get("year_index", 0)), int(state.get("planet_serial", 0))]
	var now := Time.get_ticks_msec()
	if key == _society_key or now - _society_ms < SOCIETY_MIN_MS:
		return
	_society_key = key
	_society_ms = now
	_society_view_built = view
	_society_task_gen = _planet_gen
	_society_task = WorkerThreadPool.add_task(_build_society.bind(view), false, "society view")


func _build_society(view: int) -> void:
	var t0 := Time.get_ticks_usec()
	_society_bytes = sim.society_map(view, SOCIETY_MAP_SIZE.x, SOCIETY_MAP_SIZE.y)
	_society_worker_us = Time.get_ticks_usec() - t0


# The ledger's rows, while the ledger or the outliner wants them: rebuilt on a worker once a
# season of the society's time at most, and never more often than SOCIETY_MIN_MS. Waiting
# scripts call refresh_ledger_now().
func ledger_wanted() -> bool:
	return locked() and ((ledger_panel and UiMotion.is_shown(ledger_panel)) or (outliner and outliner.wants_rows()))


func _sync_ledger(force := false) -> void:
	if _ledger_task >= 0:
		if not WorkerThreadPool.is_task_completed(_ledger_task):
			return
		WorkerThreadPool.wait_for_task_completion(_ledger_task)
		_ledger_task = -1
		_prof_worker("ledger_build_worker", _ledger_worker_us)
		if _ledger_task_gen == _planet_gen:
			var tu := Time.get_ticks_usec()
			ledger_book = _ledger_result
			ledger_changed.emit()
			_prof("ledger_apply", tu)
		_ledger_result = {}
	if not force and not ledger_wanted():
		return
	var so: Dictionary = state.get("society", {})
	var key := "%d:%d:%d" % [int(so.get("season", 0)), int(state.get("planet_serial", 0)), int(state.get("version", 0)) if so.get("paused", false) else 0]
	var now := Time.get_ticks_msec()
	if not force and (key == _ledger_key or now - _ledger_ms < SOCIETY_MIN_MS):
		return
	_ledger_key = key
	_ledger_ms = now
	_ledger_task_gen = _planet_gen
	_ledger_task = WorkerThreadPool.add_task(_build_ledger, false, "ledger")


func _build_ledger() -> void:
	var t0 := Time.get_ticks_usec()
	_ledger_result = sim.ledger_book()
	_ledger_worker_us = Time.get_ticks_usec() - t0


# The rows now, on this thread (scripted runs, and the first open after a load).
func refresh_ledger_now() -> void:
	if _ledger_task >= 0:
		WorkerThreadPool.wait_for_task_completion(_ledger_task)
		_ledger_task = -1
	ledger_book = sim.ledger_book()
	_ledger_key = ""
	ledger_changed.emit()


func toggle_ledger() -> void:
	if not interface_hidden and locked():
		ledger_panel.toggle()


# Follows a place (kind 1) or a people (kind 0), or stops (sim/ledger.h); the outliner
# shows them, and the next snapshot carries the list.
var _follow_pending := {}  # "kind:id" -> on, sent and not yet in a snapshot


func follow(kind: int, id: int, on: bool) -> void:
	sim.follow(kind, id, on)
	_follow_pending["%d:%d" % [kind, id]] = on


func follows(kind: int, id: int) -> bool:
	var key := "%d:%d" % [kind, id]
	var there := false
	var list: PackedInt32Array = state.get("society", {}).get("follows", PackedInt32Array())
	for i in range(0, list.size() - 1, 2):
		if list[i] == kind and list[i + 1] == id:
			there = true
	if _follow_pending.has(key):
		if _follow_pending[key] == there:
			_follow_pending.erase(key)  # the snapshot has caught up
		else:
			return _follow_pending[key]
	return there


# What the player follows, as [kind, id] pairs, including what was just sent.
func followed() -> Array:
	var out := []
	var list: PackedInt32Array = state.get("society", {}).get("follows", PackedInt32Array())
	for i in range(0, list.size() - 1, 2):
		if follows(list[i], list[i + 1]):
			out.append([list[i], list[i + 1]])
	for key in _follow_pending.keys():
		var parts: PackedStringArray = String(key).split(":")
		var pair := [int(parts[0]), int(parts[1])]
		if _follow_pending.get(key, false) and not out.has(pair):
			out.append(pair)
	return out


# The years between the knowledge layer's front lines: a round number giving five to ten fronts.
static func knowledge_step(span: float) -> float:
	for step in [10.0, 25.0, 50.0, 100.0, 250.0, 500.0, 1000.0]:
		if span / step <= 10.0:
			return step
	return 2500.0


func show_knowledge(k: int) -> void:
	knowledge_shown = k
	_sync_knowledge(true)


# The plates' picture and list follow the snapshot's serial; a refused edit
# says why once.
func _sync_plates() -> void:
	var serial := int(state.get("tectonic_serial", 0))
	var refusal := String(state.get("plate_refusal", ""))
	if refusal != _plate_refusal:
		_plate_refusal = refusal
		if refusal != "" and ui:
			ui.flash(refusal)
	if serial != _plate_serial:
		_plate_serial = serial
		plate_info = sim.plate_info()
		if ui:
			ui.on_plates_changed()
	if globe.overlay != Globe.PLATES or serial == _plate_map_serial:
		return
	_plate_map_serial = serial
	var bytes: PackedByteArray = sim.plate_map(PLATE_MAP_SIZE.x, PLATE_MAP_SIZE.y)
	if bytes.is_empty():
		return
	var image := Image.create_from_data(PLATE_MAP_SIZE.x, PLATE_MAP_SIZE.y, false, Image.FORMAT_RGBA8, bytes)
	var spins := PackedVector4Array()
	spins.resize(Globe.MAX_PLATES)
	for p in plate_info.get("plates", []):
		var id: int = p["id"]
		if id >= 0 and id < Globe.MAX_PLATES:
			var s: Vector3 = p["spin"]
			spins[id] = Vector4(s.x, s.y, s.z, 0.0)
	globe.set_plates(ImageTexture.create_from_image(image), spins, float(state.get("params", {}).get("radius_km", 6371.0)))


func set_overlay(index: int) -> void:
	if Globe.is_society(index) and not locked():
		return  # the society views are Part 2's
	var was_thematic := is_thematic()
	globe.set_overlay(index)
	if region_view:
		region_view.set_overlay(globe.overlay)
	if index == Globe.PLATES:
		_sync_plates()
	if index == Globe.KNOWLEDGE:
		_sync_knowledge(true)
	if Globe.is_society(index):
		_society_key = ""  # draw the new view as soon as it is built
		_society_ms = -100000
	if is_thematic() and not was_thematic and rig != null:
		rig._lens_goal = 1.0
		rig.lens = 1.0
		if rig._target_dist < rig.thematic_min_dist:
			rig._target_dist = rig.thematic_min_dist
	_sync_cartography_mode()
	if ui:
		if index == Globe.HARDSHIPS and not locked():
			if not ui.shell.showing() == "build":
				ui.toolbox.show_page("hardships")
			ui.hardships.open_layer()
		ui.on_overlay_changed(index)


# Saves happen on the sim thread; the HUD reports the result when the
# snapshot says it is done.
func save_to_slot(name: String) -> void:
	slot_name = name
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	sim.save_to_file(Game.slot_absolute_path(Game.slot_id(name)), name, Game.now_text(), "")
	if ui:
		ui.flash("Saving \"%s\"..." % name)


# `paused`: time stands still in it from the first, whatever speed it was saved at.
func load_slot(slot: String, paused := false) -> void:
	var path := Game.slot_path(slot)
	if not FileAccess.file_exists(path):
		if ui:
			ui.flash("No save named %s" % slot)
		return
	var bytes := FileAccess.get_file_as_bytes(path)
	_safe_ours = slot == Game.SAFE_SLOT  # going back to the safe point keeps it; any other planet doesn't
	sim.load_bytes(bytes)
	if paused:
		sim.set_paused(true)  # right behind the load: whatever else is asked for may wait for ticks
	sim.set_attention(stop_level())
	var info: Dictionary = SimCore.read_save_info(bytes.slice(0, 8192))
	slot_name = String(info.get("name", slot)) if not slot.begins_with(Game.AUTOSAVE_SLOT) else ""
	selected_cell = -1
	if globe:
		globe.set_selected(-1)
	_forget_planet()


func quit_to_title() -> void:
	if journey:
		journey.stop()
	if Game.soundscape:
		Game.soundscape.enter(null)
	if sim:
		sim.stop()
	Game.go_to_title()


func _restart_autosave() -> void:
	var minutes: int = Game.settings.autosave_minutes
	_autosave.stop()
	if minutes > 0 and not Game.automated:
		_autosave.start(minutes * 60.0)


func _on_settings_changed() -> void:
	GraphicsQuality.apply(get_viewport(), world_env.environment if world_env else null, sun_light)
	if society_view:
		society_view.apply_quality()
	_restart_autosave()
	_sync_developer_mode()
	_sync_attention()
	_sync_earth_units()
	_apply_view_settings()
	ui.on_settings_changed()


# Owner decision, Dec 7, 2026: the slow speeds (a second to a week a second)
# count the planet's own day; Options' "Count Earth years, not the planet's"
# makes them Earth's, with the calendar. The core holds the units, so the
# setting goes to it (and again after a load, which doesn't keep it).
func _sync_earth_units() -> void:
	if not state.get("locked", false):
		return
	var want: bool = bool(Game.settings.get("earth_years", false))
	if bool(state.get("earth_units", false)) != want:
		sim.set_earth_units(want)


# Developer mode is a player setting (Options, or F7) with a switch for each thing it can do (Game.dev):
# the globe shows raw cells, the core opens the engine's full ranges and holds what a playtest asks of time.
func _sync_developer_mode() -> void:
	if globe.raw_cells != Game.dev("dev_raw_cells"):
		globe.set_raw_cells(not globe.raw_cells)
		_sync_cartography_mode()
	if playtest:
		playtest.sync_core()
	var on: bool = Game.dev("dev_engine_ranges")
	if not state.get("has_planet", false) or state.get("busy", false):
		return
	if state.get("developer_mode", false) == on:
		_dev_sent = null
	elif _dev_sent != on:
		sim.set_developer_mode(on)
		_dev_sent = on


func toggle_developer_mode() -> void:
	Game.set_setting("developer_mode", not Game.settings.developer_mode)
	if ui:
		ui.flash("Developer mode on" if Game.settings.developer_mode else "Developer mode off")


# The autosave keeps the one before it, so a bad moment never costs both.
func _on_autosave() -> void:
	save_moment()


func save_moment() -> void:
	if not state.get("has_planet", false) or state.get("busy", false):
		return
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	sim.save_to_file(Game.slot_absolute_path(Game.AUTOSAVE_SLOT), "Autosave", Game.now_text(),
		Game.slot_absolute_path(Game.AUTOSAVE_PREVIOUS_SLOT))


# --- Per-frame -------------------------------------------------------------------

# Where the main thread's time goes, by phase (tool runs with --profile).
var profile := {}
var profile_frame := {}
var profiling := false


# A worker's time, recorded on the main thread once its task is done (off the main thread's budget).
var _society_worker_us := 0
var _ledger_worker_us := 0


func _prof_worker(key: String, us: int) -> void:
	if profiling:
		var e: Array = profile.get(key, [0.0, 0.0, 0])
		profile[key] = [e[0] + us / 1000.0, maxf(e[1], us / 1000.0), e[2] + 1]


func _prof(key: String, since: int) -> int:
	var now := Time.get_ticks_usec()
	if profiling:
		var e: Array = profile.get(key, [0.0, 0.0, 0])
		var ms := (now - since) / 1000.0
		profile[key] = [e[0] + ms, maxf(e[1], ms), e[2] + 1]
		profile_frame[key] = float(profile_frame.get(key, 0.0)) + ms
	return now


var _ui_pending := false  # the interface catches up with the snapshot a frame after its textures


# Only panels and captures that list every village need these dictionaries.
func groups() -> Array:
	if _groups_version != _version:
		_groups = sim.get_groups()
		_groups_version = _version
	return _groups


func _process(_delta: float) -> void:
	if sim == null or not _built:
		return
	_follow_act()
	var watch: Dictionary = state.get("society", {}).get("challenges", {}).get("active", {})
	if watch.get("witness", false) and rig != null and not state.get("busy", false):
		var cell: int = sim.cell_at(rig.target) if rig.distance <= 0.06 else -1
		var observation := Vector3i(int(state.get("planet_serial", 0)), int(watch.id), cell)
		if observation != _witness_state:
			_witness_state = observation
			sim.observe_challenge(cell)
	if _ui_pending:
		# The frame after a snapshot's textures went up: the people on the
		# land and the interface follow it (split so no frame does both; a
		# newer snapshot waits a frame, so a slow frame rate can't starve them).
		_ui_pending = false
		var tu := Time.get_ticks_usec()
		if state.get("has_planet", false):
			society_view.sync(state)
		tu = _prof("society_view", tu)
		snapshot_applied.emit(state)
		_prof("hud", tu)
	elif sim.latest_version() != _version and not (Game.forming() and Game.formation.wants_quiet()):
		var t := Time.get_ticks_usec()
		_version = sim.fetch_snapshot()
		_preview_version = sim.latest_preview_version()
		state = sim.get_frame_state()
		if _frame_weather and region_view.close and forecast_ready(state.get("preview", {})):
			frame_weather(weather_target, state.preview.downwind)
			_frame_weather = false
		Game.year_earth_years = float(state.get("year_earth_years", 1.0))
		t = _prof("get_state", t)
		if state.get("has_planet", false):
			var rebuilt := globe.sync_grid(sim, state)
			globe.update_data(sim, state)
			_sync_plates()
			_sync_knowledge()
			t = _prof("textures", t)
			globe.set_sky(state.get("sky", {}))
			event_view.sync(state)
			_update_sun_from_state()
			if rebuilt:
				selected_cell = -1
				globe.set_selected(-1)
			if not state.get("busy", false) and _version > _planet_gate_version and int(state.get("planet_serial", 0)) == _planet_wanted:
				_sync_fate()
				_sync_moon()
				_sync_era()
				_sync_runs()
				if not locked():
					region_view.sync_planet(state)
		t = _prof("sync_era", t)
		_sync_developer_mode()
		_sync_earth_units()
		if locked():
			_sync_attention()   # what stops time depends on the mode, which may just have been chosen
		var saves: int = state.get("saves_done", 0)
		if saves != _saves_seen:
			_saves_seen = saves
			if ui:
				var path: String = state.get("last_save_path", "")
				ui.flash(("Saved to %s" % path) if state.get("last_save_ok", false) else String(state.get("last_save_message", "")))
		_ui_pending = true
	elif sim.latest_preview_version() != _preview_version:
		var pv: Dictionary = sim.fetch_preview()
		_preview_version = int(pv.get("version", _preview_version))
		if pv.has("preview"):
			for k in ["preview", "river_preview", "shape_preview", "reveal_preview", "ease_preview", "power_preview", "act_goal", "act_caveat"]:
				state[k] = pv[k]
			if _frame_weather and region_view.close and forecast_ready(state.get("preview", {})):
				frame_weather(weather_target, state.preview.downwind)
				_frame_weather = false
			_ui_pending = true
	var t2 := Time.get_ticks_usec()
	if jumping() and not _ui_pending:
		var jp: Dictionary = sim.jump_progress()
		if jp.get("running", false) and int(jp.get("planet_serial", -1)) == int(state.get("planet_serial", -2)) \
				and int(jp.get("serial", -1)) != _jump_progress_serial:
			_jump_progress_serial = int(jp["serial"])
			state["era_years"] = float(jp["era_years"])
			var so: Dictionary = state.get("society", {})
			so["population"] = float(jp["population"])
			so["group_count"] = int(jp["group_count"])
			var j: Dictionary = so.get("jump", {})
			j["years_per_second"] = float(jp["years_per_second"])
			j["elapsed_seconds"] = float(jp["elapsed_seconds"])
			if ui:
				ui.on_jump_progress(state)
	else:
		_sync_society()
		_sync_ledger()
	t2 = _prof("ledger", t2)
	journey.direct(_delta)
	t2 = _prof("journey", t2)
	globe.set_comparing(move_toward(globe._comparing, 1.0 if weather_target != Vector3.ZERO else 0.0, _delta * 1.5))
	_poll_camera(_delta)
	_update_sun()
	_update_cursor()
	hand.hold(_delta)
	_prof("per_frame", t2)


func _update_sun_from_state() -> void:
	var orbit: Dictionary = state.get("orbit", {})
	var params: Dictionary = state.get("params", {})
	_sun_base = orbit.get("sun_direction", Vector3.RIGHT)
	_sun_time = Time.get_ticks_usec() / 1e6
	# View-side smoothing between snapshots: the star drifts west in the body
	# frame at the solar rate (derived from the published parameters).
	if params.get("tidally_locked", false) or state.get("paused", false):
		_sun_rate = 0.0
	else:
		var sidereal_years: float = params.get("day_length_hours", 24.0) / 8766.0
		var year_years: float = orbit.get("year_days", 365.25) / 365.25
		var tilt := deg_to_rad(params.get("axial_tilt_deg", 0.0))
		_sun_rate = -TAU * (1.0 / sidereal_years - cos(tilt) / year_years)


# A pause is a true pause: history and everything drawn of the world stand still. The camera and the
# interface go on. Whatever animates the world asks here. To watch a living scene while history hardly
# moves there is the slowest speed, a second a second.
func motion_running() -> bool:
	return not state.get("paused", false)


# Sprint 11: Part 2's speed nearest to so many years a second (the scripts
# name speeds by what they are, not by their place in the list).
static func part2_speed(years_per_second: float) -> int:
	var speeds: PackedFloat64Array = SimCore.society_rules()["speeds"]
	var best := 0
	for i in speeds.size():
		if absf(log(speeds[i] / years_per_second)) < absf(log(speeds[best] / years_per_second)):
			best = i
	return best


# Years a second: Earth years in Part 1, the planet's years in Part 2 (decision 4).
func speed_years_per_second() -> float:
	if state.has("speed_years_per_second"):
		return float(state["speed_years_per_second"])
	var speeds: PackedFloat64Array = SimCore.speed_values()
	return speeds[clampi(state.get("speed_index", 3), 0, speeds.size() - 1)]


# Sprint 12: whether the close-up view lets the real sun move: Part 2, close
# up, time running at an hour a second or slower (a day takes 24 s or more).
func locked_view_day_watchable(turns_per_second: float, paused: bool) -> bool:
	if not state.get("locked", false) or region_view == null or not region_view.close:
		return false
	if journey and journey.playing:
		return false
	return not paused and turns_per_second > 0.0 and turns_per_second <= 1.0 / 20.0


# Earth years a second, for the sun's motion (Part 2 converts its planet years).
func earth_years_per_second() -> float:
	var v := speed_years_per_second()
	return v * float(state.get("year_earth_years", 1.0)) if state.get("locked", false) else v


func _update_sun() -> void:
	if not state.get("has_planet", false):
		return
	var delta := get_process_delta_time()
	var paused: bool = state.get("paused", false)
	var params: Dictionary = state.get("params", {})
	var locked: bool = params.get("tidally_locked", false)
	if journey.playing:
		flow_time += delta * journey.rush()
	elif motion_running():
		flow_time += delta
	var elapsed := Time.get_ticks_usec() / 1e6 - _sun_time
	var real := _sun_base.rotated(Vector3.UP, _sun_rate * earth_years_per_second() * minf(elapsed, 0.5))
	# The real day, while the eye can follow it; past that, an illustrative
	# day and year (a logged distortion): the day-night line sweeps at one
	# turn per DISPLAY_DAY_S and the sun's height follows a year of
	# DISPLAY_YEAR_S, in step with the seasons the globe sweeps.
	var turns_per_second := absf(_sun_rate) / TAU * earth_years_per_second()
	var year_s: float = state.get("orbit", {}).get("year_days", 365.25) / 365.25 / maxf(earth_years_per_second(), 1e-9)
	illustrative_sky = not paused and not locked and turns_per_second > 0.75
	var illustrative_year: bool = not paused and not locked and (state.get("annual_climate", false) or year_s < 20.0)
	# Paused, the sky holds still where it was.
	if illustrative_sky:
		_sun_lon += signf(_sun_rate) * TAU / DISPLAY_DAY_S * delta
	elif not paused or not _sky_set:
		_sun_lon = atan2(-real.z, real.x)
	if paused and _sky_set:
		pass
	elif illustrative_year:
		_season_phase = fmod(_season_phase + TAU / DISPLAY_YEAR_S * delta, TAU)
		var tilt := deg_to_rad(params.get("axial_tilt_deg", 0.0))
		_sun_decl = lerpf(_sun_decl, -minf(tilt, PI / 2.0) * cos(_season_phase), minf(1.0, delta * 3.0))
		_season_cos = cos(_season_phase)
	else:
		_sun_decl = asin(clampf(real.y, -1.0, 1.0))
		_season_cos = 0.0
	_sky_set = true
	var sun := Vector3(cos(_sun_decl) * cos(_sun_lon), sin(_sun_decl), -cos(_sun_decl) * sin(_sun_lon))
	# The close-up view holds a grazing late-morning light, except when time
	# runs slowly enough to watch the day pass (sprint 12, review F1): at an
	# hour a second or slower the real sun moves, from the era clock.
	var watch_day: bool = locked_view_day_watchable(turns_per_second, paused)
	if sun_hold != Vector3.ZERO and not watch_day:
		sun = sun_hold.normalized()
	elif land_sun_amount > 0.0 and land_sun != Vector3.ZERO and not watch_day:
		# Low over the land, a held late-morning light, coming in with the camera.
		var held := sun.lerp(land_sun.normalized(), smoothstep(0.0, 1.0, land_sun_amount))
		sun = held.normalized() if held.length() > 1e-3 else land_sun.normalized()
	# A light to work by: with a tool in the hand the shown sun comes round to the
	# upper left of the view, so the ground under the pointer can be read at any
	# hour. The simulated sun is untouched, and the shown one goes back after.
	var at_work: bool = hand.tool != ""
	_work_light = move_toward(_work_light, 1.0 if at_work else 0.0, delta / (0.01 if Game.settings.reduce_motion else 0.8))
	if _work_light > 0.0 and sun_hold == Vector3.ZERO:
		var b := rig.camera.global_transform.basis
		var bench := (rig.target * 0.8 - b.x * 0.62 + b.y * 0.38).normalized()
		var t := smoothstep(0.0, 1.0, _work_light)
		sun = sun.slerp(bench, t) if sun.dot(bench) > -0.98 else bench
	var day_night := 1.0
	if ui and not ui.day_night_enabled:
		day_night = 0.0
	sun_direction = sun
	globe.set_sun(sun, day_night)
	_sync_lighting_and_globals(sun, day_night)
	moon_view.sun_dir = sun
	moon_view.advance(delta, motion_running(), Game.settings.reduce_motion)
	weather_view.advance(delta)
	event_view.advance(delta, flow_time, sun, day_night, Game.settings.reduce_motion)
	flow_view.advance(delta, flow_time, Game.settings.reduce_motion)
	if society_view:
		society_view.set_lighting(sun, day_night, not Game.settings.reduce_motion)
	# Seasons on the globe: the annual climate's ice range swept by the
	# illustrative year. Once people live there the snow is the real season's, eased (globe.gd, _show_seasons).
	globe.set_motion(flow_time, 0.0 if state.get("locked", false) else _season_cos, Game.settings.reduce_motion)
	# Map light for relief shading follows the camera (upper left of the view).
	# Sprint 10: from whichever camera shows the land, so the close-up view's
	# relief is lit from the upper left of the screen too.
	var cam_basis := rig.camera.global_transform.basis
	globe.set_map_light((cam_basis.z * 0.8 + cam_basis.y * 0.6 - cam_basis.x * 0.4).normalized())


# Where the light changes with the camera's height (globe radii) and distance (scripts/playtest/handoffs.gd reads them too).
const NEAR_LAND := Vector2(0.02, 0.16)         # the painted land's own light gives way to the orbit's
const LAND_CASCADES := Vector2(0.10, 0.35)     # the shadows stop following the camera's distance
const ORBIT_SHADOWS := Vector2(0.30, 0.44)     # shadows fade out
const CLOSE_LIGHT := 0.004                     # four cascades and bounce light below, two and none above
const CORNER_SHADE := 0.030                    # ambient occlusion ends
const CONTACT_KM := Vector2(0.65, 1.25)


# Synchronizes the real DirectionalLight3D sun, zoom-adaptive SSAO/shadow cascades,
# and global shader uniforms (u_camera_altitude, u_zoom_blend, u_planet_time).
func _sync_lighting_and_globals(sun: Vector3, day_night: float) -> void:
	if flat_map_active():
		RenderingServer.global_shader_parameter_set("u_planet_time", 0.0 if Game.settings.reduce_motion else flow_time)
		if sun_light:
			sun_light.visible = false
			sun_light.shadow_enabled = false
		if _land_contact:
			_land_contact.visible = false
		if air:
			air.visible = false
		if world_env and world_env.environment:
			world_env.environment.ssao_enabled = false
			world_env.environment.ssil_enabled = false
		return
	var eye := Game.stage.eye() if Game.forming() else rig.eye()
	var altitude := maxf(eye.length() - 1.0, 0.0015)
	var zoom_blend := clampf(smoothstep(0.06, 0.55, altitude), 0.0, 1.0)
	RenderingServer.global_shader_parameter_set("u_camera_altitude", altitude)
	RenderingServer.global_shader_parameter_set("u_zoom_blend", zoom_blend)
	RenderingServer.global_shader_parameter_set("u_planet_time", 0.0 if Game.settings.reduce_motion else flow_time)
	if globe:
		wonders.update()
		globe.set_horizon_altitude(altitude)
		globe.update_horizon_cull(eye)
	if air:
		air.update(sun, day_night, altitude)
		# By day the lit air hides the stars; by night it draws its own (air.gdshader).
		if _stars != null:
			_stars.transparency = air.mix_on
		if sky_life:
			sky_life.update(sun)
		if beast_view:
			beast_view.update(sun)
		if wildlife and region_view and society_view:
			wildlife.update(sun)
		if falls_view:
			falls_view.update(sun)

	# The painted look lights the land for a low camera only: a continent seen from high up takes the orbit's light.
	var near_land := (1.0 - smoothstep(NEAR_LAND.x, NEAR_LAND.y, altitude)) if (globe.overlay == 0 and day_night > 0.5) else 0.0
	if globe:
		globe.set_shadow_altitude(altitude)
	if society_view:
		society_view.set_shadow_altitude(altitude)
	if sun_light:
		var pbr_active := day_night > 0.01 and globe.overlay == 0
		var orbit_shadow_fade := 1.0 - smoothstep(ORBIT_SHADOWS.x, ORBIT_SHADOWS.y, altitude)
		if _land_contact:
			var metres := float(state.get("params", {}).get("radius_km", 6371.0)) * 1000.0
			var strength := (1.0 - smoothstep(CONTACT_KM.x * 1000.0, CONTACT_KM.y * 1000.0, rig.dist * metres)) * smoothstep(0.04, 0.24, rig.target.dot(sun))
			_land_contact.visible = pbr_active and GraphicsQuality.level() == GraphicsQuality.HIGH and strength > 0.001
			if _land_contact.visible:
				var mat := _land_contact.mesh.material as ShaderMaterial
				mat.set_shader_parameter("metres", metres)
				mat.set_shader_parameter("sun_ws", sun)
				mat.set_shader_parameter("up_ws", rig.target)
				mat.set_shader_parameter("strength", strength * day_night)
		sun_light.visible = pbr_active
		sun_light.shadow_enabled = pbr_active and orbit_shadow_fade > 0.001
		if pbr_active:
			var up_hint := Vector3.UP if absf(sun.y) < 0.96 else Vector3.RIGHT
			sun_light.global_transform = Transform3D(Basis.looking_at(-sun, up_hint), sun * 8.0)
			# Concentrate shadow cascade texels on mountain ridges during regional close-ups.
			var shadow_dist := lerpf(0.35, 5.5, zoom_blend)
			# A Richer Landscape: over the land the cascades follow the camera's distance from what it
			# looks at, so the near cascades carry the trees' and rocks' long shadows sharply (a texel
			# of about 10 to 40 m at the close view, instead of about 90 m).
			var land := 1.0 - smoothstep(LAND_CASCADES.x, LAND_CASCADES.y, altitude)
			if land > 0.0:
				shadow_dist = lerpf(shadow_dist, clampf(rig.dist * 2.8, 0.00002, 0.35), land)
			sun_light.directional_shadow_max_distance = shadow_dist
			for m in SceneryAssets.all_materials():
				(m as ShaderMaterial).set_shader_parameter("shadow_max_dist", shadow_dist * 1.15)
			# Four cascades only in true close-up (<25 km altitude); two splits above halves shadow passes.
			var want_mode := DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS \
				if (int(GraphicsQuality.value("shadow_splits")) >= 4 and altitude < CLOSE_LIGHT) \
				else DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS
			if sun_light.directional_shadow_mode != want_mode:
				sun_light.directional_shadow_mode = want_mode
			var want_blend := altitude < CLOSE_LIGHT
			if sun_light.directional_shadow_blend_splits != want_blend:
				sun_light.directional_shadow_blend_splits = want_blend
			var two := want_mode == DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS
			sun_light.directional_shadow_split_1 = lerpf(0.08, 0.34 if two else 0.30, land)   # nothing stands nearer than the ground looked at
			sun_light.directional_shadow_split_2 = lerpf(0.22, 0.44, land)
			sun_light.directional_shadow_split_3 = lerpf(0.50, 0.66, land)
			sun_light.shadow_blur = lerpf(2.0, 0.5, land)
			# The default pancake (20 radii) makes the depth range, and so the bias, many times the height
			# of a tree: no tree or rock shadow survived. Over the land the range follows the cascades.
			sun_light.directional_shadow_pancake_size = lerpf(20.0, minf(0.01, rig.dist * 1.5), land)
			sun_light.shadow_bias = lerpf(lerpf(0.014, 0.018, zoom_blend), lerpf(0.003, 0.009, smoothstep(2.5e-5, 8e-5, rig.dist)), land)
			# Close to, a hut's long evening shadow; from higher, no rings of the ground's shade on itself.
			sun_light.shadow_normal_bias = lerpf(1.6, lerpf(0.6, 2.0, smoothstep(2.5e-5, 8e-5, rig.dist)), land)
			sun_light.shadow_opacity = lerpf(1.0, 0.68, land) * orbit_shadow_fade
			var sky_light: Vector3 = state.get("sky", {}).get("light", Vector3.ONE)
			var peak := maxf(maxf(sky_light.x, sky_light.y), maxf(sky_light.z, 0.01))
			# A Richer Landscape: close to the land the sun is warmer and the shadow fill cooler and the
			# colour grade richer (the owner's renders); from orbit and in the overlays it is as before.
			sun_light.light_energy = lerpf(2.05, 2.4, near_land)
			sun_light.light_specular = 1.0
			sun_light.light_color = SUN_COLOUR_FAR.lerp(SUN_COLOUR_NEAR, near_land) * Color(
				lerpf(1.0, sky_light.x / peak, 0.45),
				lerpf(1.0, sky_light.y / peak, 0.45),
				lerpf(1.0, sky_light.z / peak, 0.45)
			)
			if air and air.visible:
				# A low sun shines gold through the air (air_sun in air.gdshaderinc), and its shadows are deep.
				var low := (1.0 - smoothstep(0.08, 0.62, rig.target.dot(sun))) * air.mix_on
				sun_light.light_color *= Color(1.0, 1.0, 1.0).lerp(Color(1.03, 0.87, 0.66), low)
				sun_light.light_energy *= lerpf(1.0, 2.0, low) * lerpf(1.0, 0.30, air.gloom()) * (1.0 + 0.10 * air.clear)   # under a storm the light comes from all round
				sun_light.light_specular = 1.0 - 0.94 * smoothstep(0.1, 0.8, air.gloom())   # and no sun glints on a river under it
				sun_light.light_color *= Color.WHITE.lerp(Color(1.10, 1.0, 0.82) if air.warm > 0.0 else Color(0.90, 0.98, 1.10), absf(air.warm) * air.mix_on)
				sun_light.shadow_opacity = lerpf(sun_light.shadow_opacity, 0.90, air.mix_on)
	if world_env and world_env.environment:
		var env := world_env.environment
		var want_ssao := bool(GraphicsQuality.value("ssao")) and altitude < CORNER_SHADE
		if env.ssao_enabled != want_ssao:
			env.ssao_enabled = want_ssao
		var want_ssil := bool(GraphicsQuality.value("ssil")) and altitude < CLOSE_LIGHT
		if env.ssil_enabled != want_ssil:
			env.ssil_enabled = want_ssil
		# A share of the view at every zoom: a doorway's shade close to, a valley's from afar.
		var reach := minf(altitude, rig.dist)
		env.ssao_radius = minf(reach * 0.042, 0.055)
		env.ssil_radius = minf(reach * 0.095, 0.12)
		env.ambient_light_energy = lerpf(0.24, 0.36, near_land) if (globe.overlay == 0 and day_night > 0.5) else 0.0
		env.tonemap_exposure = lerpf(0.98, 1.08, near_land)
		env.adjustment_brightness = lerpf(1.02, 1.04, near_land)
		env.ambient_light_color = AMBIENT_FAR.lerp(AMBIENT_NEAR, near_land)
		env.adjustment_saturation = lerpf(1.07, 1.17, near_land)
		env.background_color = SPACE
		if air and air.visible:
			# The whole sky lights the shade, not only the blue of it: greens stay green out of the sun.
			env.ambient_light_color = env.ambient_light_color.lerp(AMBIENT_AIR, air.mix_on)
			env.ambient_light_energy = lerpf(env.ambient_light_energy, 0.62 * lerpf(0.90, 1.0, smoothstep(0.05, 0.40, rig.target.dot(sun))) + 0.85 * air.gloom(), air.mix_on)
			# Where a pixel is part land, part sky, the space behind the sky would show as a black speck.
			env.background_color = SPACE.lerp(Color(0.20, 0.27, 0.37), air.mix_on * smoothstep(-0.1, 0.12, rig.target.dot(sun)))
			env.adjustment_saturation = lerpf(env.adjustment_saturation, 0.88, air.mix_on)
		env.adjustment_contrast = lerpf(1.05, 1.09, near_land)
		if air and air.visible:
			# Deep shade and a held-back exposure: the light is what stands out.
			# After dark the eye opens again.
			var up_yet := smoothstep(-0.14, 0.06, rig.target.dot(sun))
			env.adjustment_contrast = lerpf(env.adjustment_contrast, lerpf(1.06, 1.10, up_yet), air.mix_on)
			env.tonemap_exposure = lerpf(env.tonemap_exposure, lerpf(1.55, 0.90, up_yet), air.mix_on)


func _update_cursor() -> void:
	var ring_km := 0.0
	hand.hover = Vector3.ZERO
	if hand.tool != "" and not (_right_down or _middle_down):
		hand.hover = _hover_override if _hover_override != Vector3.ZERO else (pick(get_viewport().get_mouse_position()) if _pointer_on_map() else Vector3.ZERO)
	if hand.hover != Vector3.ZERO:
		ring_km = hand.rings()[0][0]
	if weather_tool >= 0:
		if weather_tool == RIVER_TOOL:
			ring_km = 20.0
		elif weather_tool == EASE_TOOL:
			ring_km = float(SimCore.plate_rules()["ease_reach_km"])
		elif is_power(weather_tool):
			# A spring's drawn wells; a pass's districts; plague and blight: the near neighbours they reach.
			var pr: Dictionary = SimCore.society_rules()["powers"]
			var cells2: int = maxi(1, int(state.get("cell_count", 655362)))
			var r_km2: float = state.get("params", {}).get("radius_km", 6371.0)
			ring_km = float(pr["spring_draw_km"]) if weather_tool == SPRING_TOOL else (
				sqrt(4.0 * PI / float(cells2)) * r_km2 * 1.6 if weather_tool == PASS_TOOL else (
				float(pr["spread_radius_km"]) if weather_tool == SPREAD_TOOL else 140.0))
		elif weather_tool in [SHAPE_TOOL, REVEAL_TOOL]:
			# One district (and for the brush its ring): about a district and a half across.
			var cells: int = maxi(1, int(state.get("cell_count", 655362)))
			var r_km: float = state.get("params", {}).get("radius_km", 6371.0)
			ring_km = sqrt(4.0 * PI / float(cells)) * r_km * (1.6 if weather_tool == SHAPE_TOOL else 0.6)
		else:
			ring_km = float(weather_rule(weather_tool)["radius_km"])
	if ring_km <= 0.0 or not state.get("has_planet", false):
		globe.set_cursor(Vector3.UP, 0.0)
		rain_hover = Vector3.ZERO
		return
	var dir := hand.hover if hand.tool != "" else pick(get_viewport().get_mouse_position())
	if weather_target != Vector3.ZERO:
		dir = weather_target
	elif weather_tool >= 0 and _hover_override != Vector3.ZERO:
		dir = _hover_override
	rain_hover = dir if weather_tool >= 0 else Vector3.ZERO
	# A place held before the view had reached it was out of the tool's reach then: ask again.
	if weather_target != Vector3.ZERO and Time.get_ticks_msec() - _preview_asked_ms > 400 and not rig.flying() \
			and String(state.get("preview", {}).get("reason", "")).begins_with("Too far from the view"):
		_preview_tool_sent = -2
	# The core previews the armed tool where the pointer rests (debounced at 12.5 Hz during motion).
	var now_pv := Time.get_ticks_msec()
	if weather_tool >= 0 and dir != Vector3.ZERO and (weather_tool != _preview_tool_sent or (now_pv - _preview_asked_ms >= 80 and dir.angle_to(_preview_sent) > 0.003)):
		_preview_sent = dir
		_preview_tool_sent = weather_tool
		_preview_asked_ms = now_pv
		sim.set_tool_preview(weather_tool, dir, wind_turn)
	if dir == Vector3.ZERO:
		globe.set_cursor(Vector3.UP, 0.0)
		return
	var radius_km: float = state.get("params", {}).get("radius_km", 6371.0)
	globe.set_cursor(dir, ring_km / radius_km)
	# The ring turns red where the tool cannot work, amber while a stroke presses against gravity's limit.
	globe.set_cursor_state(hand.tool != "" and hand.seen["state"] != BrushCheck.OK, hand.working() and state.get("stroke_limited", false))


# The pointer is over the planet's view, not over a panel.
func _pointer_on_map() -> bool:
	var under := get_viewport().gui_get_hovered_control()
	return under == null or under.mouse_filter == Control.MOUSE_FILTER_IGNORE


# --- Input -------------------------------------------------------------------------

# Nothing held, armed or half-done carries over to another planet or save:
# no tool, brush or act armed, no stroke open, no button held, no camera drag.
func reset_interaction_state() -> void:
	_release_buttons()
	if hand:
		hand.reset()
	_plate_serial = -1
	if globe:
		set_tool(-1)
	else:
		weather_tool = -1
	if ui:
		ui.show_inspector(false)


func _release_buttons() -> void:
	_pending_release.clear()
	_left_down = false
	_right_down = false
	_middle_down = false


# A drag ended where _unhandled_input never hears it (the button released
# over a panel) or the window lost focus mid-drag: let go, so the camera
# doesn't keep turning and no brush stroke stays open.
func _input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		var button := (event as InputEventMouseButton).button_index
		if button not in [MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE]:
			return
		if event.pressed:
			# A release over UI can still be queued when the next press arrives.
			# Finish the old gesture now, never on the next drag's first frame.
			_after_release(button)
		else:
			_pending_release[button] = true
			_after_release.call_deferred(button)


func _after_release(button: int) -> void:
	if not _pending_release.erase(button):
		return
	if button == MOUSE_BUTTON_LEFT and _left_down:
		_left_down = false
		_end_gesture(Vector3.ZERO)
	elif button == MOUSE_BUTTON_RIGHT and _right_down:
		_right_down = false
	elif button == MOUSE_BUTTON_MIDDLE and _middle_down:
		_middle_down = false


func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT or what == NOTIFICATION_WM_WINDOW_FOCUS_OUT:
		if hand:  # not yet there while the scene is built behind the formation film
			hand.abort()
		_release_buttons()


func _unhandled_input(event: InputEvent) -> void:
	if sim == null or not _built or Game.forming():
		return
	if pause_menu and pause_menu.is_open:
		if Controls.pressed(event, "cancel"):
			pause_menu.back()
		return
	if commit_panel and commit_panel.is_open:
		if Controls.pressed(event, "cancel"):
			commit_panel.close()
		return
	if start_picker and start_picker.is_open:
		# The globe stays live to turn and inspect; keys other than Esc are held back so time stays still.
		if event is InputEventKey or event is InputEventAction:
			if Controls.pressed(event, "cancel"):
				start_picker.back()
			return
	# The ages of life hold the view (scripts/life).
	if journey.playing:
		journey.key(event)
		return
	if name_dialog and name_dialog.is_open:
		return
	if event is InputEventMouseButton and (event as InputEventMouseButton).button_index in _POINTER_BUTTONS:
		var mb := event as InputEventMouseButton
		if mb.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN, MOUSE_BUTTON_WHEEL_LEFT, MOUSE_BUTTON_WHEEL_RIGHT]:
			if mb.pressed:
				_wheel(mb)
			return
		elif mb.button_index == MOUSE_BUTTON_LEFT:
			# A page that changes as its button is let go leaves that release to the
			# land behind it: only a click that began on the land is the land's.
			if not mb.pressed and not _left_down:
				return
			if mb.pressed and (_right_down or _middle_down):
				return
			_left_down = mb.pressed
			if not mb.pressed:
				if hand.working():
					_end_gesture(pick(mb.position))
				elif _drag_moved < 4.0:
					_select_at(mb.position)
				return
			_drag_moved = 1e9  # consumed presses must never select on release
			if weather_tool >= 0:
				# Weather is held where it was clicked, to compare, and paid for in the workspace; Shift casts it at once.
				if is_weather(weather_tool) and not mb.shift_pressed:
					aim_weather(weather_tool, pick(mb.position))
				else:
					_cast_tool(mb.position)
				return
			if hand.tool == "flatten" and mb.shift_pressed:
				var at := pick(mb.position)
				if at != Vector3.ZERO:
					hand.sample_height(at)
				return
			if hand.tool != "" and hand.press(pick(mb.position)):
				return
			if mb.double_click:
				_focus_at(mb.position)
			else:
				_drag_moved = 0.0
		elif mb.pressed:
			# Navigation takes over a chord. A pending path or aim must not
			# commit at the new camera position, even on a deferred release.
			_interrupt_left()
			if mb.button_index == MOUSE_BUTTON_RIGHT:
				_right_down = true
				_right_moved = 0.0
			else:
				_middle_down = true
		elif mb.button_index == MOUSE_BUTTON_RIGHT and _right_down:
			_right_down = false
			if _right_moved == 0.0:
				cancel(true)
		elif mb.button_index == MOUSE_BUTTON_MIDDLE:
			_middle_down = false
	elif event is InputEventMouseMotion:
		var mm := event as InputEventMouseMotion
		if _right_down:
			_right_moved += mm.relative.length()
			if flat_map_active():
				flat_map.drag(mm.relative)
			else:
				rig.drag(mm.relative)
		elif _middle_down:
			if not flat_map_active():
				rig.orbit(mm.relative)
		elif _left_down:
			_drag_moved += mm.relative.length()
			if hand.working():
				hand.drag(pick(mm.position))
	elif event.is_pressed() and not event.is_echo():
		var id := Controls.matched(event)
		if id != "":
			do_action(id)


# The buttons that point, turn and zoom; any other button (the side buttons)
# can be bound to an action.
const _POINTER_BUTTONS := [MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE, MOUSE_BUTTON_WHEEL_UP,
	MOUSE_BUTTON_WHEEL_DOWN, MOUSE_BUTTON_WHEEL_LEFT, MOUSE_BUTTON_WHEEL_RIGHT]


# Double-click: the point clicked, whatever stands there, comes to the middle of the clear map at the same
# distance, and the view holds it. (The click before it has selected what is there.)
func _focus_at(screen_pos: Vector2) -> void:
	var dir := pick(screen_pos)
	if dir == Vector3.ZERO:
		playtest.clicked(screen_pos, dir, "double-click on the sky")
		return
	playtest.clicked(screen_pos, dir, "double-click on the land")
	travel.centre(dir)


# A place the pointer is on, for the event trace.
func _place_hit(info: Dictionary) -> String:
	return "%s (place %d)" % [GameShell.name_of(sim.get_group(int(info["group"]))), int(info["group"])]


# Held keys move, turn, tilt and zoom the view, each frame: the camera
# actions of the layout and, when the setting is on, the pointer at the
# screen's edge. Typing in a field, a menu or the film holds them back.
const CAMERA_PAN_PX := 320.0    # a held key moves the view as a drag of this many pixels a second
const CAMERA_TURN_PX := 240.0   # turns it (about 70 degrees a second close up)
const CAMERA_TILT_PX := 150.0
const CAMERA_ZOOM_STEPS := 6.0  # wheel steps a second
const EDGE_PX := 6.0


func _poll_camera(delta: float) -> void:
	if Game.forming() or curated_booting or (pause_menu and pause_menu.is_open) or (journey and journey.playing) or (name_dialog and name_dialog.is_open) or (
			commit_panel and commit_panel.is_open):
		return
	if get_viewport().gui_get_focus_owner() is LineEdit or get_viewport().gui_get_focus_owner() is TextEdit:
		return
	var move := Vector2(_held("camera_left") - _held("camera_right"), _held("camera_forward") - _held("camera_back"))
	if Game.settings.get("edge_pan", false) and DisplayServer.window_is_focused():
		var at := get_viewport().get_mouse_position()
		var size := get_viewport().get_visible_rect().size
		if Rect2(Vector2.ZERO, size).has_point(at):
			move.x += float(at.x <= EDGE_PX) - float(at.x >= size.x - EDGE_PX)
			move.y += float(at.y <= EDGE_PX) - float(at.y >= size.y - EDGE_PX)
	var turn := _held("camera_rotate_left") - _held("camera_rotate_right")
	var tilt := _held("camera_tilt_up") - _held("camera_tilt_down")
	var zoom := _held("zoom_in") - _held("zoom_out")
	if move == Vector2.ZERO and turn == 0.0 and tilt == 0.0 and zoom == 0.0:
		return
	_interrupt_left()
	move = move.limit_length(1.0)
	if flat_map_active():
		if move != Vector2.ZERO:
			flat_map.drag(move * CAMERA_PAN_PX * delta)
		if zoom != 0.0:
			flat_map.zoom(zoom * CAMERA_ZOOM_STEPS * delta)
		return
	if move != Vector2.ZERO:
		rig.drag(move * CAMERA_PAN_PX * delta)
	if turn != 0.0 or tilt != 0.0:
		rig.orbit(Vector2(-turn * CAMERA_TURN_PX, tilt * CAMERA_TILT_PX) * delta)
	if zoom != 0.0:
		rig.zoom(zoom * CAMERA_ZOOM_STEPS * delta)


func _interrupt_left() -> void:
	if _left_down:
		hand.abort()
		_left_down = false


func _held(id: String) -> float:
	return 1.0 if Input.is_action_pressed(id, true) else 0.0


# One gesture, button down to button up, is one undo step.
func _end_gesture(at: Vector3) -> void:
	if hand.working():
		hand.release(at)


func _wheel(mb: InputEventMouseButton) -> void:
	if _over_panel():
		return
	var up := mb.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_LEFT]
	var sideways := mb.button_index in [MOUSE_BUTTON_WHEEL_LEFT, MOUSE_BUTTON_WHEEL_RIGHT]
	if hand.tool != "" and (mb.shift_pressed or sideways):
		hand.step(0, up)
	elif hand.tool != "" and mb.ctrl_pressed:
		hand.step(1, up)
	elif weather_tool == SHAPE_TOOL and mb.ctrl_pressed:
		shape_step_by(1 if up else -1)
	elif weather_tool == SHAPE_TOOL and (mb.shift_pressed or sideways) and mode_rules().get("broad_land", false):
		shape_reach_by(1 if up else -1)
	elif not sideways:
		_interrupt_left()
		if flat_map_active():
			flat_map.zoom(1.0 if up else -1.0, mb.position)
			return
		# Toward the point under the pointer, as map apps do. Close by the place selected, toward that
		# place itself: from high up a pointer a little off a town is kilometres off it.
		rig.zoom(1.0 if up else -1.0, _selected_near(mb.position) if not rig.held else Vector3.ZERO)


const NEAR_SELECTED_PX := 70.0


func _selected_near(at: Vector2) -> Vector3:
	var id := int(ui.shell.about().get("group", -1)) if locked() and ui.shell.showing() == "place" else -1
	var g: Dictionary = sim.get_group(id) if id >= 0 else {}
	if not g.is_empty():
		var site: Vector3 = ui.shell.site_of(g)
		if not rig.behind(site) and rig.screen_point(site).distance_to(at) < NEAR_SELECTED_PX:
			return site.normalized()
	return rig.pick(at)


# Godot hands a panel the wheel first and the map what the panel leaves over, so a list at its end would
# move the land behind it. A wheel turned over any panel is the panel's. (Pins stand on the map itself.)
func _over_panel() -> bool:
	var at: Node = get_viewport().gui_get_hovered_control()
	while at is Control:
		if at.has_meta("pin"):
			return false
		if (at as Control).mouse_filter == Control.MOUSE_FILTER_STOP:
			return true
		at = at.get_parent()
	return false


func undo() -> void:
	hand.abort()
	sim.undo()
	last_edit_ms = Time.get_ticks_msec()


func redo() -> void:
	hand.abort()
	sim.redo()
	last_edit_ms = Time.get_ticks_msec()


# Standard Controls: the tool slots. In the age of life each holds one power.
# Before it, the first ten pick from the page of the toolbox that is open, and
# the second bank (Ctrl) opens its pages.
const BUILD_TABS := ["Planet", "Land", "Water", "Climate", "Geology", "Riches", "Events"]
const PART2_SLOTS := [SHAPE_TOOL, REVEAL_TOOL, EASE_TOOL, RIVER_TOOL, 0, 1, 6, 7, 8, -1,
	# Powers That Grow: the second bank (Ctrl and a number): weather over years, then the land and life.
	9, 10, 11, 12, SPRING_TOOL, PASS_TOOL, PLAGUE_TOOL, BLIGHT_TOOL, SPREAD_TOOL, -1]


# The tool slot (0-based) that holds a tool of the age of life; -1 if none.
static func slot_of_tool(tool: int) -> int:
	return PART2_SLOTS.find(tool) if tool >= 0 else -1


# What a slot holds, before the age of life or after it.
static func tool_slot_name(slot: int, part2: bool) -> String:
	if not part2:
		if slot < Controls.TOOL_BANK:
			return "Tool %d of the open page" % (slot + 1)
		return "%s page" % BUILD_TABS[slot - Controls.TOOL_BANK] if slot - Controls.TOOL_BANK < BUILD_TABS.size() else "(empty)"
	return tool_name(PART2_SLOTS[slot]) if PART2_SLOTS[slot] >= 0 else "(empty)"


func use_slot(slot: int) -> void:
	if locked():
		var tool: int = PART2_SLOTS[slot]
		if tool >= 0:
			set_tool(tool if weather_tool != tool else -1)
		return
	if slot >= Controls.TOOL_BANK:
		if slot - Controls.TOOL_BANK < BUILD_TABS.size():
			ui._show_section(slot - Controls.TOOL_BANK)
		return
	var tools: Array = WorldHand.PAGES[hand.page]
	if slot < tools.size() and hand.can_use(tools[slot]):
		if ui.shell.showing() != "build":
			ui.toolbox.show_page(hand.page)
		hand.toggle(tools[slot])


# The key actions (scripts/controls.gd), in both parts. Camera movement is
# polled each frame (_poll_camera); the rest act once per press.
func do_action(id: String) -> void:
	if id.begins_with("tool_") and id.trim_prefix("tool_").is_valid_int():
		use_slot(int(id.trim_prefix("tool_")) - 1)
		return
	if id.begins_with("map_view_") and id.trim_prefix("map_view_").is_valid_int():
		set_overlay(int(id.trim_prefix("map_view_")) - 1)
		return
	if id.begins_with("society_view_") and id.trim_prefix("society_view_").is_valid_int():
		var v := Globe.SOCIETY + int(id.trim_prefix("society_view_")) - 1
		set_overlay(0 if globe.overlay == v else v)
		return
	match id:
		"undo", "redo":
			if locked():
				if ui:
					ui.flash("The planet is locked: nothing to undo")
			elif id == "undo":
				undo()
			else:
				redo()
		"ledger":
			toggle_ledger()
		"toggle_interface":
			toggle_interface()
		"toggle_sun", "toggle_moon", "toggle_clouds":
			toggle_view(id.replace("toggle_", "show_"))
		"pause":
			toggle_pause()
		"speed_up":
			set_speed(int(state.get("speed_index", 1 if locked() else 3)) + 1)
		"speed_down":
			set_speed(maxi(int(state.get("speed_index", 1 if locked() else 3)) - 1, 0))
		"run_to_event":
			run_to_event()
		"tool_less", "tool_more":
			var step := -1 if id == "tool_less" else 1
			if locked():
				if is_weather(weather_tool):
					set_wind_turn(clampi(wind_turn + step, -1, 1))
				elif weather_tool == SHAPE_TOOL:
					shape_step_by(step)
			else:
				hand.step(0, step > 0, 1.25)
		"tool_flip":
			flip_tool()
		"cancel":
			cancel(false)
		"map_view_next", "map_view_prev":
			set_overlay(posmod(globe.overlay + (1 if id == "map_view_next" else -1), Globe.OVERLAYS.size()))
		"toggle_map_projection":
			toggle_map_projection()
		"toggle_water_preview":
			if water_preview:
				water_preview.toggle()
		"toggle_weather_preview":
			if weather_preview:
				weather_preview.toggle()
		"weather_view_next", "weather_view_prev":
			if weather_preview and weather_preview.on:
				weather_preview.step_view(1 if id == "weather_view_next" else -1)
		"apply_proposal":
			if water_preview and not locked():
				water_preview.apply()
		"toggle_close_up":
			toggle_region_view()
		"arrive":
			rig.arrive()
		"focus_home":
			focus_home()
		"quicksave":
			save_to_slot("Quicksave")
		"quickload":
			load_slot(Game.slot_id("Quicksave"))
		"developer_mode":
			toggle_developer_mode()
		"report_problem":
			playtest.report_problem()
		"copy_view":
			playtest.copy_view()
		"rename":
			rename_under_pointer()
		"help":
			if ui:
				ui.toggle_help()
		"toggle_day_night":
			if ui:
				ui.toggle_day_night()
		"toggle_minimaps":
			if ui:
				ui.toggle_minimaps()
		"record":
			if locked():
				toggle_history()
		"atlas":
			if locked():
				toggle_atlas()
		"chronicles":
			if locked():
				toggle_chronicles()
		"flame":
			if locked() and ui:
				ui.part2.toggle_flame()


# X: the armed tool's other way. Part 2: the land tool raises or lowers, the
# weather follows the prevailing wind again. Part 1: select the paired
# action; riches are taken away instead of added.
func flip_tool() -> void:
	if locked():
		if is_weather(weather_tool):
			set_wind_turn(0)
		elif weather_tool == SHAPE_TOOL:
			set_shape(not shape_raise, shape_step)
		elif weather_tool == PASS_TOOL:
			set_pass_open(not pass_open)
		elif weather_tool == SPREAD_TOOL:
			set_spread_plant(not spread_plant)
		return
	if hand.flip_text() == "":
		return
	hand.flip()
	if ui:
		ui.flash(Controls.text(hand.flip_text() + " · {tool_flip} swaps"))


# Esc, or a right-click (from_click): the tool down; Esc then closes what lies
# over the map, goes a step back in the workspace, and at last opens the menu.
func cancel(from_click: bool) -> void:
	if weather_tool >= 0:
		set_tool(-1)
		return
	if hand.working() and not from_click:
		hand.abort()   # the gesture first, then the tool
		return
	if water_preview and not water_preview.proposal.is_empty():
		water_preview.discard()   # then what was proposed
		return
	if hand.tool != "":
		hand.take("")
		return
	if weather_preview and weather_preview.on and not from_click:
		weather_preview.set_on(false)
		return
	if from_click or close_open_panel() or (ui and ui.shell.cancel()):
		return
	pause_menu.open()


# Home: the homeland close up. Before the age of life, the selected place.
func focus_home() -> void:
	if locked():
		if flat_map_active():
			flat_map.fly_to(region_view.center, rig.thematic_min_dist)
		elif region_view.close:
			travel.over(region_view.center)
		else:
			come_down(false, region_view.center)
	elif selected_cell >= 0 and _selected_dir != Vector3.ZERO:
		if flat_map_active():
			flat_map.fly_to(_selected_dir, flat_map.current_dist())
		else:
			rig.focus_on(_selected_dir, rig.target_distance, 0.6)


# The sun, the moon and the clouds can each be hidden (sprint 4, Connie's
# notes): the sun's light stays on the planet, the moon keeps raising tides,
# and hiding the clouds keeps the ash, haze and steam. Saved in the settings.
func toggle_interface() -> void:
	interface_hidden = not interface_hidden
	ui.visible = not interface_hidden
	if interface_hidden:
		if UiMotion.is_shown(ledger_panel):
			ledger_panel.toggle()
	society_view.set_focus({})
	society_view.apply_view_settings()


func toggle_view(key: String) -> void:
	Game.set_setting(key, not Game.settings[key])
	ui.on_view_changed()


func _apply_view_settings() -> void:
	if rig != null:
		rig.set_thematic_min_dist(float(Game.settings.get("thematic_min_dist", CameraRig.THEMATIC_MIN_DIST)))
	if society_view:
		society_view.apply_view_settings()
	_sync_cartography_mode()
	globe.set_show_sun(Game.settings.show_sun)
	globe.set_show_clouds(Game.settings.show_clouds)
	moon_view.show_moon = Game.settings.show_moon
	moon_view.set_moon(state.get("fate", {}).get("has_moon", false), state.get("fate", {}).get("moon_mass", 0.0),
		state.get("fate", {}).get("moon_distance", 60.0))


func _select_at(screen_pos: Vector2) -> void:
	# The start picker reads the place clicked (and lets the globe turn as usual).
	if start_picker and start_picker.is_open:
		var start_dir := pick(screen_pos)
		if start_dir != Vector3.ZERO:
			start_picker.pick(start_dir)
		return
	if interface_hidden:
		return
	var dir := pick(screen_pos)
	if dir == Vector3.ZERO:
		playtest.clicked(screen_pos, dir, "the sky")
		return
	if locked() and ui and not globe.raw_cells:
		if ui.part2.pick_community(dir):
			playtest.clicked(screen_pos, dir, "a community to help")
			return
		var ruin: Dictionary = society_view.ruin_at(screen_pos)
		if not ruin.is_empty():
			if ui.shell.showing() == "atlas":
				var rkey := String(ruin.get("atlas_key", ""))
				if rkey != "":
					playtest.clicked(screen_pos, dir, "an old site in Atlas (%s)" % rkey)
					ui.shell.open_atlas("ruin", rkey)
					return
			playtest.clicked(screen_pos, dir, "an old site (record %d)" % int(ruin["record"]))
			show_record_chain(int(ruin["record"]))
			return
		var info: Dictionary = society_view.hover_info(screen_pos)
		if info.has("site"):
			playtest.clicked(screen_pos, dir, _place_hit(info))
			if ui.shell.showing() == "atlas":
				ui.shell.open_atlas("settlement", int(info["group"]))
			else:
				ui.shell.select_place(int(info["group"]))
			return
		if ui.shell.showing() == "atlas":
			var pid: int = sim.land_people_at(dir)
			if pid >= 0:
				playtest.clicked(screen_pos, dir, "people %d in Atlas" % pid)
				ui.shell.open_atlas("people", pid)
				return
			return
		if info.has("pair_a"):   # before the river it crosses: a click takes what the tip named
			playtest.clicked(screen_pos, dir, "a trade route (places %d and %d)" % [int(info["pair_a"]), int(info["pair_b"])])
			ui.shell.select_route(int(info["pair_a"]), int(info["pair_b"]), info.get("pair_points", PackedVector3Array()))
			return
		var river := society_view.river_at(dir)
		if river != Vector3.ZERO:
			playtest.clicked(screen_pos, dir, "a river")
			ui.part2.select_river(river)
			return
		if info.has("route"):
			playtest.clicked(screen_pos, dir, "a route")
			ui.part2.pin_route(screen_pos, info)
			return
		playtest.clicked(screen_pos, dir, "the land")
		ui.shell.select_land(dir)
		return
	selected_cell = sim.cell_at(dir)
	playtest.clicked(screen_pos, dir, "cell %d" % selected_cell)
	_selected_dir = dir
	globe.set_selected(selected_cell)
	if ui:
		ui.show_inspector(true)
