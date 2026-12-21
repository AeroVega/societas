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
const QUICKSAVE_SLOT := "quicksave"
const TITLE_SCENE := "res://scenes/title.tscn"
const NEW_GAME_SCENE := "res://scenes/new_game.tscn"
const MAIN_SCENE := "res://scenes/main.tscn"
const TEMPLATE_DIR := "res://assets/templates/"

const RESOLUTIONS := [Vector2i(1280, 720), Vector2i(1600, 900), Vector2i(1920, 1080), Vector2i(2560, 1440),
	Vector2i(3840, 2160)]
const AUTOSAVE_MINUTES := [0, 2, 5, 10, 15, 30]  # 0: off
# The order matches InterruptKind in society.h.
const PAUSE_EVENTS := [
	"Food warning", "Hunger", "Migration", "Mana milestones",
	"Settlement milestones", "First harvest", "New peoples", "First contact",
	"New stories", "Raid warning", "Raids", "War begins", "Peace",
	"New practices", "Disasters affecting people", "Geological warnings",
]
const ATTENTION_MASK := 1 << 16
const ATTENTION_SCALED := 2  # News That Scales: Attention::Problems (scaled to the world)
const ATTENTION_DEFAULT := ATTENTION_SCALED
const ATTENTION_LEGACY_DEFAULT := ATTENTION_MASK | (1 << 11) | (1 << 14)
const VIEW_SETTINGS := ["show_sun", "show_moon", "show_clouds", "show_labels", "show_routes"]

signal settings_changed
signal controls_changed

var soundscape: Node
var _quitting := false
var theme: Theme
var templates: Array = []
var settings := {
	"resolution": Vector2i(2560, 1440),
	"fullscreen": false,
	"vsync": true,
	"ui_scale": 1.0,
	"autosave_minutes": 5,
	"music": 52,
	"ambience": 50,
	"developer_mode": false,
	"reduce_motion": false,
	"minimaps_shown": true,
	"minimaps": [0, 1, 2, 3, 4, 5, 6, 7],  # the overlays that have a mini map
	# What the globe shows besides the planet (sprint 4): each can be hidden.
	"show_sun": true,
	"show_moon": true,
	"show_clouds": true,
	"show_labels": true,
	"show_routes": true,
	# Part 2 (sprint 6, News That Scales): scaled by default, with per-kind overrides.
	"attention": ATTENTION_DEFAULT,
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


# "year" or "Earth year", for labels that name the unit.
func part2_year_word() -> String:
	return "Earth year" if settings.get("earth_years", false) else "year"


# What the main scene should start with: {"new": config} or {"load": path}.
var _pending: Dictionary = {}
var world_surface := false  # presentation only, never written to player settings or saves
var automated := false  # started by a tool script (benchmark, screenshots, review kit)
# Where saves and settings live. Test runs point these elsewhere, so they never
# touch the player's own files.
var save_dir := "user://saves/"
var _before_story := ""
var story_error := ""
var settings_path := "user://settings.cfg"
# Menu screenshots for the docs: --ui-shot=<png> captures the menu scene the
# game opens with and quits; --ui-panel=load|options opens that panel first.
var ui_shot := ""
var ui_panel := ""


func _ready() -> void:
	# Sprint 12: say what the game renders with (Vulkan and Forward+, from project.godot).
	var r: Dictionary = GraphicsQuality.driver_report()
	print("Societas renders with %s (%s)" % [r["rendering_driver"], r["rendering_method"]])
	theme = UiTheme.build()
	add_child(UiMotion.new())  # every control answers with motion (scripts/ui/motion.gd)
	var args := OS.get_cmdline_user_args()
	world_surface = args.has("--world-surface")
	if world_surface:
		args.remove_at(args.find("--world-surface"))
	for a in args:
		if a.begins_with("--ui-shot="):
			ui_shot = a.trim_prefix("--ui-shot=")
		elif a.begins_with("--ui-panel="):
			ui_panel = a.trim_prefix("--ui-panel=")
		elif a.begins_with("--ui-scale="):
			settings.ui_scale = clampf(float(a.trim_prefix("--ui-scale=")), 0.75, 1.5)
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
		load_settings()
		apply_display_settings()
	apply_ui_scale()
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
	_load_audio(cfg)
	var res: String = cfg.get_value("display", "resolution", "%dx%d" % [settings.resolution.x, settings.resolution.y])
	var parts := res.split("x")
	if parts.size() == 2 and parts[0].is_valid_int() and parts[1].is_valid_int():
		settings.resolution = Vector2i(int(parts[0]), int(parts[1]))
	settings.fullscreen = bool(cfg.get_value("display", "fullscreen", settings.fullscreen))
	settings.vsync = bool(cfg.get_value("display", "vsync", settings.vsync))
	settings.ui_scale = clampf(float(cfg.get_value("interface", "ui_scale", settings.ui_scale)), 0.75, 1.5)
	var minutes := int(cfg.get_value("game", "autosave_minutes", settings.autosave_minutes))
	settings.autosave_minutes = minutes if minutes in AUTOSAVE_MINUTES else 5
	settings.developer_mode = bool(cfg.get_value("developer", "developer_mode", settings.developer_mode))
	settings.reduce_motion = bool(cfg.get_value("interface", "reduce_motion", settings.reduce_motion))
	settings.minimaps_shown = bool(cfg.get_value("interface", "minimaps_shown", settings.minimaps_shown))
	for key in VIEW_SETTINGS:
		settings[key] = bool(cfg.get_value("view", key, settings[key]))
	var attention := int(cfg.get_value("game", "attention", ATTENTION_DEFAULT))
	if attention == ATTENTION_LEGACY_DEFAULT:
		# Upgrade former War+Upheaval default to News That Scales.
		attention = ATTENTION_SCALED
	var valid_att := (attention >= 0 and attention <= 3) or (attention >= ATTENTION_MASK and attention < 2 * ATTENTION_MASK)
	settings.attention = attention if valid_att else ATTENTION_DEFAULT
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
	var maps = cfg.get_value("interface", "minimaps", settings.minimaps)
	if maps is Array:
		var clean: Array = []
		for m in maps:
			if (m is int or m is float) and int(m) >= 0 and int(m) < 16 and not clean.has(int(m)):
				clean.append(int(m))
		settings.minimaps = clean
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
	cfg.set_value("display", "resolution", "%dx%d" % [settings.resolution.x, settings.resolution.y])
	cfg.set_value("display", "fullscreen", settings.fullscreen)
	cfg.set_value("display", "vsync", settings.vsync)
	cfg.set_value("interface", "ui_scale", settings.ui_scale)
	cfg.set_value("game", "autosave_minutes", settings.autosave_minutes)
	for key in ["music", "ambience"]:
		cfg.set_value("audio", key, settings[key])
	cfg.set_value("developer", "developer_mode", settings.developer_mode)
	cfg.set_value("interface", "reduce_motion", settings.reduce_motion)
	cfg.set_value("interface", "minimaps_shown", settings.minimaps_shown)
	cfg.set_value("interface", "minimaps", settings.minimaps)
	for key in VIEW_SETTINGS:
		cfg.set_value("view", key, settings[key])
	cfg.set_value("game", "attention", settings.attention)
	cfg.set_value("game", "news_overrides", settings.news_overrides)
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


# --- The title flow ------------------------------------------------------------------

# Enter this scope before listing story saves as well as starting a new story.
# Keep the tool/test namespace if the title is being exercised by a test.
func story_slots(enabled: bool) -> void:
	if enabled and _before_story == "":
		_before_story = save_dir
		save_dir = save_dir.path_join("stories/")
	elif not enabled and _before_story != "":
		save_dir = _before_story
		_before_story = ""


func start_story(kind: String, bytes: PackedByteArray) -> void:
	story_slots(true)
	_pending = {"story": kind, "bytes": bytes}
	get_tree().change_scene_to_file(MAIN_SCENE)


func start_new(config: Dictionary) -> void:
	_pending = {"new": config}
	get_tree().change_scene_to_file(MAIN_SCENE)


func start_load(slot: String) -> void:
	_pending = {"load": slot}
	get_tree().change_scene_to_file(MAIN_SCENE)


func take_pending() -> Dictionary:
	var p := _pending
	_pending = {}
	return p


func go_to_title() -> void:
	story_slots(false)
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


# Legacy presets are accepted by scripted walkthroughs and older settings files.
static func pause_mask(value: int) -> int:
	match value:
		0: return ATTENTION_MASK
		1: return ATTENTION_LEGACY_DEFAULT
		2: return ATTENTION_LEGACY_DEFAULT | (1 << 5) | (1 << 12) | (1 << 15)
		3: return (2 * ATTENTION_MASK - 1) & ~((1 << 0) | (1 << 1) | (1 << 9) | (1 << 10))
	return value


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
			# Switch into scaled mode if a legacy mask was active, then cycle Auto -> Always -> Never -> Auto.
			if int(settings.attention) >= ATTENTION_MASK or int(settings.attention) == 0:
				set_setting("attention", ATTENTION_SCALED)
			var next_mode := (news_override(id) + 1) % 3
			set_news_override(id, next_mode)
		refresh_pause_menu(popup))


func refresh_pause_menu(popup: PopupMenu) -> void:
	var att := int(settings.attention)
	var muted := att == 0 or att == ATTENTION_MASK
	popup.set_item_checked(popup.get_item_index(_MENU_SCALED), not muted)
	popup.set_item_checked(popup.get_item_index(_MENU_MUTE), muted)
	for i in PAUSE_EVENTS.size():
		var idx := popup.get_item_index(i)
		var mode := news_override(i)
		if att >= ATTENTION_MASK:
			var on := (att & (1 << i)) != 0
			popup.set_item_text(idx, PAUSE_EVENTS[i] + ("  ·  Always" if on else "  ·  Never"))
			popup.set_item_checked(idx, on)
		elif mode == 1:
			popup.set_item_text(idx, PAUSE_EVENTS[i] + "  ·  Always")
			popup.set_item_checked(idx, true)
		elif mode == 2:
			popup.set_item_text(idx, PAUSE_EVENTS[i] + "  ·  Never")
			popup.set_item_checked(idx, false)
		else:
			popup.set_item_text(idx, PAUSE_EVENTS[i] + "  ·  Auto")
			popup.set_item_checked(idx, false)
