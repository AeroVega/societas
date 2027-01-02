# Autoload "Game": what lives across scenes. The player's settings (Godot's,
# never the simulation's), the shared theme, the save slots on disk, and the
# start the title flow hands to the main scene.
extends Node

const SAVE_EXT := ".societas"
const AUTOSAVE_SLOT := "autosave"
const AUTOSAVE_PREVIOUS_SLOT := "autosave_previous"
const SAFE_SLOT := "last_safe_point"  # written when the first warning sign of a runaway appears
const BEFORE_LIFE_SLOT := "before_the_age_of_life"  # the designed world, written just before the commit
const EMERGENCE_SLOT := "the_first_tool_users"  # the people emerged, written just before Sandbox or Chronicles is chosen
const TITLE_SCENE := "res://scenes/title.tscn"
const NEW_GAME_SCENE := "res://scenes/new_game.tscn"
const MAIN_SCENE := "res://scenes/main.tscn"
const TEMPLATE_DIR := "res://assets/templates/"

const RESOLUTIONS := [Vector2i(1280, 720), Vector2i(1600, 900), Vector2i(1920, 1080), Vector2i(2560, 1440),
	Vector2i(3840, 2160)]
const TEXT_SIZES := [1.0, 1.15, 1.3]
const TEXT_SIZE_NAMES := ["Normal (100%)", "Large (115%)", "Larger (130%)"]
const AUTOSAVE_MINUTES := [0, 2, 5, 10, 15, 30]  # 0: off
# The order matches InterruptKind in society.h.
const PAUSE_EVENTS := [
	"Food warning", "Hunger", "Migration", "Mana milestones",
	"Settlement milestones", "First harvest", "New peoples", "First contact",
	"New stories", "Raid warning", "Raids", "War begins", "Peace",
	"New practices", "Disasters affecting people", "Geological warnings",
]
const ATTENTION_SCALED := 2  # News That Scales: Attention::Problems (scaled to the world)
const ATTENTION_DEFAULT := ATTENTION_SCALED
# What may stop time in a world that is not managed (settings.watch_stops): nothing unless chosen.
const WATCH_STOPS := ["Never", "Turning points", "Crises and warnings"]
const WATCH_STOP_LEVELS := [0, 1, 2]  # the core's Attention for each
const VIEW_SETTINGS := ["show_sun", "show_moon", "show_clouds", "show_labels", "show_routes"]
const DEV_SETTINGS := ["developer_mode", "dev_readout", "dev_raw_cells", "dev_engine_ranges", "dev_uncapped", "dev_no_stops"]

signal settings_changed
signal controls_changed

var soundscape: Node
var formation: FormationFilm
var stage: Primordial   # the opening's asteroid field, kept from the title to the planet (Primordial.ensure)
var _quitting := false
var theme: Theme
var templates: Array = []
var settings := {
	"tutorial_enabled": true,
	"guide_world": 0,
	"guide_people": 0,
	"guide_camera_done": false,
	"guide_cast": "",
	"guide_paused": false,
	"resolution": Vector2i(2560, 1440),
	"fullscreen": false,
	"vsync": true,
	"ui_scale": 1.0,
	"text_size": 1.0,
	"autosave_minutes": 5,
	"music": 52,
	"ambience": 50,
	"developer_mode": false,
	# What developer mode turns on, each on its own (the developer panel, scripts/playtest).
	"dev_readout": true,          # the camera and the clock, and the simulation's timings
	"dev_raw_cells": false,       # the simulation's cells instead of the drawn land
	"dev_engine_ranges": false,   # the sliders open to all the engine can run
	"dev_uncapped": true,         # every speed in Chronicles
	"dev_no_stops": false,        # news never stops time
	"reduce_motion": false,
	"reduce_flashes": false,      # impacts dimmed, no lightning, the seasons' colours held steady at every fast speed
	"formation_film": true,  # a new planet's formation plays before Part 1 (scripts/opening/formation_film.gd)
	"minimaps_shown": false,
	# What the globe shows besides the planet (sprint 4): each can be hidden.
	"show_sun": true,
	"show_moon": true,
	"show_clouds": true,
	"show_labels": true,
	"show_routes": true,
	# Cartography: flat 2D Equal Earth ("flat") or 3D globe ("globe") for thematic layers,
	# and minimum thematic camera distance in planet radii (only True colour zooms to street level).
	"thematic_projection": "flat",
	"thematic_min_dist": CameraRig.THEMATIC_MIN_DIST,
	# Part 2 (sprint 6, News That Scales): scaled by default, with per-kind overrides.
	"attention": ATTENTION_DEFAULT,  # under the management layer
	"watch_stops": 0,               # otherwise (WATCH_STOPS)
	# Simulation First (January 1, 2027): the world is watched. On, this brings back the management layer that
	# direction retired: Mana, Acumen, powers and prices in Chronicles, challenges, the Flame (main.gd, managing).
	"management": false,
	"news_overrides": {},  # kind (int) -> 1 (Always) or 2 (Never); omitted is 0 (Auto)
	# Sprint 12: graphics quality (GraphicsQuality.NAMES; High is the game as before).
	"graphics": 2,
	# Sprint 12 (owner's decision 4): Part 2 counts the planet's years; this shows Earth years instead.
	"earth_years": false,
	# Standard Controls: the layout the keys started from (Controls.PRESETS),
	# screen-edge panning, and every action's keys (Controls.actions()).
	"controls_preset": "strategy",
	"edge_pan": false,
	"controls": {},
}
# Sprint 12 (owner's decision 4): Part 2's one calendar. The society's times
# count the planet's years from the emergence; with the Earth-years setting the
# calendar shows Earth years instead. The main scene keeps the planet's year
# (in Earth years) here from each snapshot.
var year_earth_years := 1.0


func part2_years(planet_years: float) -> float:
	return planet_years * year_earth_years if settings.get("earth_years", false) else planet_years


# The calendar year a society time falls in (year 1 the first).
func part2_year(planet_years: float) -> int:
	return int(floor(part2_years(planet_years))) + 1


# The society time a calendar year begins at.
func planet_years_at(year: int) -> float:
	return float(year - 1) / (year_earth_years if settings.get("earth_years", false) else 1.0)


# How much of a sudden light shows: all of it, or a share with Options > Reduce flashes.
func flash_share() -> float:
	return 0.12 if settings.reduce_flashes else 1.0


# Whether one of developer mode's switches (DEV_SETTINGS) is on, which needs developer mode on too.
func dev(key: String) -> bool:
	return settings.developer_mode and settings[key]


# "year" or "Earth year", for labels that name the unit.
func part2_year_word() -> String:
	return "Earth year" if settings.get("earth_years", false) else "year"


# What the main scene should start with: {"new": config} or {"load": path}.
var _pending: Dictionary = {}
var automated := false  # started by a tool script (benchmark, screenshots, review kit)
var returning_profile := false   # existing saves found on disk or prior tutorial finished
var _tutorial_saved := false     # user explicitly persisted a tutorial preference
var onboarding := OnboardingMetrics.new()
# Where saves and settings live. Test runs point these elsewhere, so they never
# touch the player's own files.
var save_dir := "user://saves/"
var settings_path := "user://settings.cfg"
# Menu screenshots for the docs: --ui-shot=<png> captures the menu scene the
# game opens with and quits; --ui-panel=load|options opens that panel first.
var ui_shot := ""
var ui_panel := ""


func _ready() -> void:
	# Sprint 12: say what the game renders with (Vulkan and Forward+, from project.godot).
	var r: Dictionary = GraphicsQuality.driver_report()
	print("Societas renders with %s (%s)" % [r["rendering_driver"], r["rendering_method"]])
	theme = ShellTheme.theme()
	add_child(UiMotion.new())  # every control answers with motion (scripts/ui/motion.gd)
	var args := OS.get_cmdline_user_args()
	for a in args:
		if a.begins_with("--ui-shot="):
			ui_shot = a.trim_prefix("--ui-shot=")
		elif a.begins_with("--ui-panel="):
			ui_panel = a.trim_prefix("--ui-panel=")
		elif a.begins_with("--ui-scale="):
			settings.ui_scale = clampf(float(a.trim_prefix("--ui-scale=")), 0.75, 1.5)
		elif a.begins_with("--text-size="):
			settings.text_size = clampf(float(a.trim_prefix("--text-size=")), 1.0, 1.35)
		elif a.begins_with("--graphics="):  # sprint 12: a graphics preset for tool runs (0 Low, 1 Medium, 2 High)
			settings.graphics = clampi(int(a.trim_prefix("--graphics=")), 0, 2)
	automated = args.size() > 0 and ui_shot == ""
	# Tool runs save (safe points, quicksaves, settings) in files of their
	# own, so a screenshot or benchmark never overwrites the player's.
	if args.size() > 0:
		save_dir = "user://tool_saves/"
		settings_path = "user://tool_settings.cfg"
	if ui_shot != "":
		_capture_menu.call_deferred()
	_load_templates()
	# Tool runs use the default settings, so benchmarks and screenshots never
	# depend on the player's.
	if not automated and ui_shot == "":
		# Existing players keep their opening workspace and load saves without a forced tutorial.
		if DirAccess.dir_exists_absolute(save_dir) and not DirAccess.get_files_at(save_dir).is_empty():
			returning_profile = true
			settings.tutorial_enabled = false
			settings.guide_world = -1
			settings.guide_people = -1
		load_settings()
		apply_display_settings()
	else:
		settings.tutorial_enabled = false
		settings.guide_world = -1
		settings.guide_people = -1
	apply_ui_scale()
	apply_text_size()
	_apply_controls()
	var playtest := false
	for arg in args:
		if arg.begins_with("--open="):
			playtest = true
	if playtest:
		var cfg := ConfigFile.new()
		if cfg.load(settings_path) == OK:
			_load_audio(cfg)
	if (DisplayServer.get_name() != "headless" and (args.is_empty() or playtest)) or args.has("--check-audio"):
		soundscape = preload("res://scripts/soundscape.gd").new()
		add_child(soundscape)
		get_tree().auto_accept_quit = false


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST and soundscape:
		quit_game()


func quit_game() -> void:
	if _quitting:
		return
	_quitting = true
	if soundscape:
		soundscape.stop_all()
		# Let the audio thread retire queued playbacks before freeing streams.
		await get_tree().create_timer(0.16, true, false, true).timeout
	get_tree().quit()


func _load_audio(cfg: ConfigFile) -> void:
	for key in ["music", "ambience"]:
		settings[key] = clampi(int(cfg.get_value("audio", key, settings[key])), 0, 100)


func _load_templates() -> void:
	var data = JSON.parse_string(FileAccess.get_file_as_string(TEMPLATE_DIR + "templates.json"))
	if data is Dictionary:
		templates = data.get("templates", [])


func _capture_menu() -> void:
	for i in 30:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(ui_shot)
	print("saved ", ui_shot)
	get_tree().quit()


# --- Settings (user://settings.cfg) -----------------------------------------------

func load_settings() -> void:
	var cfg := ConfigFile.new()
	if cfg.load(settings_path) != OK:
		return
	var limits := {"guide_world": 4, "guide_people": 5}
	for key in limits:
		var step = cfg.get_value("guide", key, settings[key])
		if typeof(step) == TYPE_INT:
			settings[key] = clampi(step, -1, int(limits[key]))
	if cfg.has_section_key("guide", "tutorial_enabled"):
		var tut = cfg.get_value("guide", "tutorial_enabled", settings.tutorial_enabled)
		if typeof(tut) == TYPE_BOOL:
			settings.tutorial_enabled = tut
			_tutorial_saved = true
	elif int(settings.guide_world) < 0 and int(settings.guide_people) < 0:
		returning_profile = true
		settings.tutorial_enabled = false
	var cam_done = cfg.get_value("guide", "camera_done", false)
	settings.guide_camera_done = typeof(cam_done) == TYPE_BOOL and cam_done
	var paused = cfg.get_value("guide", "paused", false)
	settings.guide_paused = typeof(paused) == TYPE_BOOL and paused
	var cast = cfg.get_value("guide", "cast", "")
	settings.guide_cast = cast if typeof(cast) == TYPE_STRING else ""
	_load_audio(cfg)
	var res: String = cfg.get_value("display", "resolution", "%dx%d" % [settings.resolution.x, settings.resolution.y])
	var parts := res.split("x")
	if parts.size() == 2 and parts[0].is_valid_int() and parts[1].is_valid_int():
		settings.resolution = Vector2i(int(parts[0]), int(parts[1]))
	settings.fullscreen = bool(cfg.get_value("display", "fullscreen", settings.fullscreen))
	settings.vsync = bool(cfg.get_value("display", "vsync", settings.vsync))
	settings.ui_scale = clampf(float(cfg.get_value("interface", "ui_scale", settings.ui_scale)), 0.75, 1.5)
	settings.text_size = clampf(float(cfg.get_value("interface", "text_size", settings.text_size)), 1.0, 1.35)
	var minutes := int(cfg.get_value("game", "autosave_minutes", settings.autosave_minutes))
	settings.autosave_minutes = minutes if minutes in AUTOSAVE_MINUTES else 5
	for key in DEV_SETTINGS:
		settings[key] = bool(cfg.get_value("developer", key, settings[key]))
	settings.reduce_motion = bool(cfg.get_value("interface", "reduce_motion", settings.reduce_motion))
	settings.reduce_flashes = bool(cfg.get_value("interface", "reduce_flashes", settings.reduce_flashes))
	settings.formation_film = bool(cfg.get_value("interface", "formation_film", settings.formation_film))
	settings.minimaps_shown = bool(cfg.get_value("interface", "minimaps_shown", settings.minimaps_shown))
	for key in VIEW_SETTINGS:
		settings[key] = bool(cfg.get_value("view", key, settings[key]))
	var proj := String(cfg.get_value("view", "thematic_projection", settings.thematic_projection))
	settings.thematic_projection = proj if proj in ["flat", "globe"] else "flat"
	settings.thematic_min_dist = clampf(float(cfg.get_value("view", "thematic_min_dist", settings.thematic_min_dist)),
		CameraRig.THEMATIC_MIN_FLOOR, CameraRig.THEMATIC_MIN_CEIL)
	var attention := int(cfg.get_value("game", "attention", ATTENTION_DEFAULT))
	settings.attention = attention if (attention >= 0 and attention <= 3) else ATTENTION_DEFAULT
	settings.watch_stops = clampi(int(cfg.get_value("game", "watch_stops", 0)), 0, WATCH_STOPS.size() - 1)
	settings.management = bool(cfg.get_value("game", "management", settings.management))
	var overrides = cfg.get_value("game", "news_overrides", {})
	var clean_overrides := {}
	if overrides is Dictionary:
		for k in overrides:
			var ki := int(k)
			var mode := int(overrides[k])
			if ki >= 0 and ki < PAUSE_EVENTS.size() and mode in [1, 2]:
				clean_overrides[ki] = mode
	settings.news_overrides = clean_overrides
	settings.graphics = clampi(int(cfg.get_value("display", "graphics", settings.graphics)), 0, 2)
	settings.earth_years = bool(cfg.get_value("game", "earth_years", settings.earth_years))
	var preset := String(cfg.get_value("controls", "preset", "strategy"))
	settings.controls_preset = preset if preset in Controls.PRESETS else "strategy"
	settings.edge_pan = bool(cfg.get_value("controls", "edge_pan", false))
	var saved := {}
	if cfg.has_section("bindings"):
		for id in cfg.get_section_keys("bindings"):
			saved[id] = cfg.get_value("bindings", id, [])
	settings.controls = Controls.clean(saved, settings.controls_preset)


func save_settings() -> void:
	var cfg := ConfigFile.new()
	cfg.set_value("guide", "tutorial_enabled", bool(settings.tutorial_enabled))
	for key in ["guide_world", "guide_people"]:
		cfg.set_value("guide", key, settings[key])
	cfg.set_value("guide", "camera_done", bool(settings.guide_camera_done))
	cfg.set_value("guide", "paused", settings.guide_paused)
	cfg.set_value("guide", "cast", settings.guide_cast)
	cfg.set_value("display", "resolution", "%dx%d" % [settings.resolution.x, settings.resolution.y])
	cfg.set_value("display", "fullscreen", settings.fullscreen)
	cfg.set_value("display", "vsync", settings.vsync)
	cfg.set_value("interface", "ui_scale", settings.ui_scale)
	cfg.set_value("interface", "text_size", settings.text_size)
	cfg.set_value("game", "autosave_minutes", settings.autosave_minutes)
	for key in ["music", "ambience"]:
		cfg.set_value("audio", key, settings[key])
	for key in DEV_SETTINGS:
		cfg.set_value("developer", key, settings[key])
	cfg.set_value("interface", "reduce_motion", settings.reduce_motion)
	cfg.set_value("interface", "reduce_flashes", settings.reduce_flashes)
	cfg.set_value("interface", "formation_film", settings.formation_film)
	cfg.set_value("interface", "minimaps_shown", settings.minimaps_shown)
	for key in VIEW_SETTINGS:
		cfg.set_value("view", key, settings[key])
	cfg.set_value("view", "thematic_projection", settings.thematic_projection)
	cfg.set_value("view", "thematic_min_dist", settings.thematic_min_dist)
	cfg.set_value("game", "attention", settings.attention)
	cfg.set_value("game", "watch_stops", settings.watch_stops)
	cfg.set_value("game", "news_overrides", settings.news_overrides)
	cfg.set_value("game", "management", settings.management)
	cfg.set_value("display", "graphics", settings.graphics)
	cfg.set_value("game", "earth_years", settings.earth_years)
	cfg.set_value("controls", "preset", settings.controls_preset)
	cfg.set_value("controls", "edge_pan", settings.edge_pan)
	var bindings := controls()
	for id in bindings:
		cfg.set_value("bindings", id, bindings[id])
	cfg.save(settings_path)


# --- Controls (scripts/controls.gd) -----------------------------------------------

# Every action's keys: the saved bindings, or the layout's defaults.
func controls() -> Dictionary:
	if (settings.controls as Dictionary).is_empty():
		settings.controls = Controls.defaults(settings.controls_preset)
	return settings.controls


func set_controls(bindings: Dictionary) -> void:
	settings.controls = Controls.clean(bindings, settings.controls_preset)
	save_settings()
	_apply_controls()


# A layout puts every key back to its defaults; RTS also pans at the screen's edge.
func use_controls_preset(preset: String) -> void:
	settings.controls_preset = preset if preset in Controls.PRESETS else "strategy"
	settings.edge_pan = settings.controls_preset == "rts"
	settings.controls = Controls.defaults(settings.controls_preset)
	save_settings()
	_apply_controls()
	settings_changed.emit()


func _apply_controls() -> void:
	Controls.apply(controls())
	controls_changed.emit()


func set_setting(key: String, value) -> void:
	settings[key] = value
	save_settings()
	if key in ["resolution", "fullscreen", "vsync"]:
		apply_display_settings()
	elif key == "ui_scale":
		apply_ui_scale()
	elif key == "text_size":
		apply_text_size()
	settings_changed.emit()


func apply_display_settings() -> void:
	# Sprint 12 (input delay): vsync as mailbox, no tearing and the newest frame
	# shown, so a click shows a frame sooner than the queue of plain vsync;
	# Godot falls back to plain vsync where the driver has no mailbox.
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_MAILBOX if settings.vsync else DisplayServer.VSYNC_DISABLED)
	if settings.fullscreen:
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN)
	else:
		var screen := DisplayServer.screen_get_usable_rect()
		if settings.resolution.x >= screen.size.x or settings.resolution.y >= screen.size.y:
			# As large as the screen allows: a maximized window.
			DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_MAXIMIZED)
			return
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED)
		DisplayServer.window_set_size(settings.resolution)
		DisplayServer.window_set_position(screen.position + (screen.size - settings.resolution) / 2)


func apply_ui_scale() -> void:
	get_tree().root.content_scale_factor = settings.ui_scale


func apply_text_size() -> void:
	ShellTheme.text_scale = clampf(float(settings.get("text_size", 1.0)), 1.0, 1.35)
	ShellTheme.refresh_theme()
	OpeningLook.refresh_theme()
	if get_tree() and get_tree().root:
		ShellTheme.rescale_tree(get_tree().root)


# --- The title flow ------------------------------------------------------------------

# New Game tutorial toggle default: ON for fresh profiles, respected when saved or returning.
func new_game_tutorial_default() -> bool:
	if _tutorial_saved:
		return bool(settings.tutorial_enabled)
	if returning_profile or (DirAccess.dir_exists_absolute(save_dir) and not DirAccess.get_files_at(save_dir).is_empty()):
		return false
	return true


# Applies the New Game Tutorial toggle before starting a curated or custom campaign.
func apply_tutorial_choice(enabled: bool, persist := true) -> void:
	settings.tutorial_enabled = enabled
	_tutorial_saved = true
	settings.guide_paused = false
	settings.guide_cast = ""
	settings.guide_camera_done = false
	settings.guide_world = 0 if enabled else -1
	settings.guide_people = 0 if enabled else -1
	if persist:
		save_settings()


# Launches the curated ready-made world straight into Chronicles (no formation film wait).
func start_curated(config: Dictionary) -> void:
	onboarding.begin_session("curated", bool(settings.tutorial_enabled), returning_profile)
	_pending = {"curated": config.duplicate()}
	get_tree().change_scene_to_file(MAIN_SCENE)


func start_new(config: Dictionary) -> void:
	_pending = {"new": config}
	get_tree().change_scene_to_file(MAIN_SCENE)


# A new planet the player asked for: its formation plays (or, with the film off or motion
# reduced, a short fade) while the main scene is built behind it. The planet is made at once
# and held at its first moment until the film hands it over (WorldConfig::hold). `sheet`, the
# screen the player confirmed on, fades out over the film's first moments.
func form_planet(config: Dictionary, sheet: Control = null) -> void:
	if forming():
		return
	onboarding.begin_session("custom", bool(settings.tutorial_enabled), returning_profile)
	var cfg := config.duplicate()
	cfg["hold"] = true
	_pending = {"new": cfg}
	formation = FormationFilm.new()
	get_tree().root.add_child(formation)
	if sheet != null:
		formation.see_off(sheet)
	ResourceLoader.load_threaded_request(MAIN_SCENE)
	while ResourceLoader.load_threaded_get_status(MAIN_SCENE) == ResourceLoader.THREAD_LOAD_IN_PROGRESS:
		await get_tree().process_frame
	var scene := ResourceLoader.load_threaded_get(MAIN_SCENE) as PackedScene
	if scene == null or get_tree().change_scene_to_packed(scene) != OK:
		push_error("The main scene could not be opened.")
		formation.queue_free()
		formation = null
		_pending = {}
		Primordial.dismiss()
		go_to_title()


# Whether the formation film has the screen.
func forming() -> bool:
	return formation != null and is_instance_valid(formation) and formation.playing


func start_load(slot: String) -> void:
	_pending = {"load": slot}
	get_tree().change_scene_to_file(MAIN_SCENE)


func take_pending() -> Dictionary:
	var p := _pending
	_pending = {}
	return p


func go_to_title() -> void:
	get_tree().change_scene_to_file(TITLE_SCENE)


func go_to_new_game() -> void:
	get_tree().change_scene_to_file(NEW_GAME_SCENE)


# The default start: Earth-like presets on seed 1.
static func default_config() -> Dictionary:
	return {"seed": 1, "start_mode": "seeded", "presets": {}}


# Reads a template's bytes for a config that names one.
func with_template_bytes(config: Dictionary) -> Dictionary:
	var cfg := config.duplicate()
	if cfg.get("start_mode", "") == "template":
		cfg["template_bytes"] = FileAccess.get_file_as_bytes(TEMPLATE_DIR + String(cfg.get("template_file", "")))
	return cfg


# --- Save slots (user://saves/<slot>.societas) ----------------------------------------

# A slot id from a name: lower case letters, digits and underscores.
static func slot_id(name: String) -> String:
	var out := ""
	for ch in name.strip_edges().to_lower():
		if (ch >= "a" and ch <= "z") or (ch >= "0" and ch <= "9"):
			out += ch
		elif ch == " " or ch == "_" or ch == "-":
			out += "_"
	return out.left(48) if out != "" else "planet"


func slot_path(slot: String) -> String:
	return save_dir + slot + SAVE_EXT


func slot_absolute_path(slot: String) -> String:
	return ProjectSettings.globalize_path(slot_path(slot))


static func now_text() -> String:
	return Time.get_datetime_string_from_system(false, true)


# Every slot with its header, newest first. Reads only each file's first
# few kilobytes; whole planets are never loaded to list them.
func list_slots() -> Array:
	var out := []
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(save_dir))
	var dir := DirAccess.open(save_dir)
	if dir == null:
		return out
	for file in dir.get_files():
		if not file.ends_with(SAVE_EXT):
			continue
		var path := save_dir + file
		var f := FileAccess.open(path, FileAccess.READ)
		if f == null:
			continue
		var head := f.get_buffer(mini(8192, f.get_length()))
		f.close()
		var info: Dictionary = SimCore.read_save_info(head)
		info["slot"] = file.trim_suffix(SAVE_EXT)
		info["path"] = path
		info["modified"] = FileAccess.get_modified_time(path)
		if String(info.get("name", "")) == "":
			info["name"] = info["slot"]
		if String(info.get("saved_at", "")) == "":
			info["saved_at"] = Time.get_datetime_string_from_unix_time(info["modified"], true)
		out.append(info)
	out.sort_custom(func(a, b): return a["modified"] > b["modified"])
	return out


# The age of a planet, as the slot list and the clock show it.
static func sentence(text: String) -> String:
	return text.substr(0, 1).to_upper() + text.substr(1) if text != "" else text


static func format_age(years: float) -> String:
	if years >= 1e9:
		return "%.3f billion years" % (years / 1e9)
	if years >= 1e6:
		return "%.2f million years" % (years / 1e6)
	if years >= 1e4:
		return "%s years" % _thousands(years)
	return "%.1f years" % years


static func _thousands(v: float) -> String:
	var s := "%d" % int(round(v))
	var out := ""
	while s.length() > 3:
		out = "," + s.substr(s.length() - 3) + out
		s = s.substr(0, s.length() - 3)
	return s + out


const _MENU_SCALED := 100
const _MENU_MUTE := 101
const _MENU_RESET := 102


func news_override(kind: int) -> int:
	var ov: Dictionary = settings.get("news_overrides", {})
	return int(ov.get(kind, 0))


func set_news_override(kind: int, mode: int) -> void:
	var ov: Dictionary = settings.get("news_overrides", {}).duplicate()
	if kind == -1:
		ov.clear()
	elif mode in [1, 2]:
		ov[kind] = mode
	else:
		ov.erase(kind)
	set_setting("news_overrides", ov)


func setup_pause_menu(menu: MenuButton) -> void:
	menu.tooltip_text = "Events pause when they matter at your world's scale. Followed places and places you acted on always report. Click a kind to override (Auto / Always / Never)."
	var popup := menu.get_popup()
	popup.add_check_item("Scaled to world (default)", _MENU_SCALED)
	popup.add_check_item("Mute all pauses", _MENU_MUTE)
	popup.add_separator("Overrides (click to cycle Auto / Always / Never)")
	for i in PAUSE_EVENTS.size():
		popup.add_check_item(PAUSE_EVENTS[i], i)
	popup.add_separator()
	popup.add_item("Reset overrides to Auto", _MENU_RESET)
	popup.hide_on_checkable_item_selection = false
	popup.about_to_popup.connect(refresh_pause_menu.bind(popup))
	popup.id_pressed.connect(func(id: int):
		if id == _MENU_SCALED:
			set_setting("attention", ATTENTION_SCALED)
		elif id == _MENU_MUTE:
			set_setting("attention", 0)
		elif id == _MENU_RESET:
			set_setting("attention", ATTENTION_SCALED)
			set_news_override(-1, 0)
		elif id >= 0 and id < PAUSE_EVENTS.size():
			if int(settings.attention) == 0:
				set_setting("attention", ATTENTION_SCALED)
			var next_mode := (news_override(id) + 1) % 3
			set_news_override(id, next_mode)
		refresh_pause_menu(popup))


func refresh_pause_menu(popup: PopupMenu) -> void:
	var att := int(settings.attention)
	var muted := att == 0
	popup.set_item_checked(popup.get_item_index(_MENU_SCALED), not muted)
	popup.set_item_checked(popup.get_item_index(_MENU_MUTE), muted)
	for i in PAUSE_EVENTS.size():
		var idx := popup.get_item_index(i)
		var mode := news_override(i)
		if mode == 1:
			popup.set_item_text(idx, PAUSE_EVENTS[i] + "  ·  Always")
			popup.set_item_checked(idx, true)
		elif mode == 2:
			popup.set_item_text(idx, PAUSE_EVENTS[i] + "  ·  Never")
			popup.set_item_checked(idx, false)
		else:
			popup.set_item_text(idx, PAUSE_EVENTS[i] + "  ·  Auto")
			popup.set_item_checked(idx, false)
