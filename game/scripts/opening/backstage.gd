# Gets the main scene's heavy things into memory while the opening shows: its scripts, the
# shaders it starts with (compiling one stops the picture for up to a tenth of a second, and
# only the main thread can) and the models. One thing a frame, mostly while the splash holds
# still, so that the main scene can later be put together behind the formation film without
# stopping it. Nothing depends on this: whatever has not been done yet is loaded where it is
# used, as ever. What is loaded stays for the rest of the run, as it would after the first game.
class_name Backstage
extends Node

const FILES := ["res://scenes/main.tscn", "res://scripts/ui/hud.gd", "res://scripts/moon_view.gd", "res://scripts/event_view.gd",
	"res://assets/textures/surface_albedo.png", "res://assets/textures/surface_normal.png",
	"res://assets/art/foliage/leaves.png", "res://assets/art/foliage/far.png"]
const SHADERS := ["globe", "globe_solid", "globe_cells", "globe_true", "globe_true_solid", "clouds", "atmosphere", "horizon_sky", "sun", "wind_arrow", "moon",
	"land_contact", "air", "scenery", "foliage", "settlement_cluster", "far_mark", "trade_route", "cartographic_territory",
	"cartographic_border", "road", "farmland", "far_road", "map_glyph", "plume", "streak", "waterfall", "fall_mist", "fall_churn", "birds", "motes", "minimap", "hardship_minimap"]
const LAND := ["region_true", "region_true_interior", "region_true_close", "region_true_near"]
const LAND_PLAIN := ["region_plain", "region_plain_interior"]

static var wait := false        # something on screen is moving: not now
static var _kept := []          # what has been loaded, for the rest of the run
static var _todo := []
static var _begun := false
static var _models := false


static func done() -> bool:
	return _begun and _todo.is_empty() and _models


func _ready() -> void:
	if _begun:
		return
	_begun = true
	for path in FILES:
		_todo.append(_load.bind(path))
	for file in (LAND_PLAIN if GraphicsQuality.level() == GraphicsQuality.LOW else LAND) + SHADERS:
		var path := "res://assets/shaders/%s.gdshader" % file
		if ResourceLoader.exists(path):
			_todo.append(_compile.bind(path))


func _process(_delta: float) -> void:
	if wait:
		return
	if not _todo.is_empty():
		(_todo.pop_front() as Callable).call()
	elif SceneryAssets.load_next():
		_models = true
		set_process(false)


static func _load(path: String) -> void:
	_kept.append(load(path))


# A shader is compiled when a material first takes it.
static func _compile(path: String) -> void:
	var m := ShaderMaterial.new()
	m.shader = load(path)
	_kept.append(m)
