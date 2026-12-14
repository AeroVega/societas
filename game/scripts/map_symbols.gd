# The one table of the settlement symbols the high views draw (settlement_cluster.gdshader draws
# them; society_view.gd and settlement_labels.gd read the same numbers for clicks and names).
# The cell is the symbol's place in the atlas (tools/map_atlas.py): 0 to 5 are a farming
# people's ranks (Farmsteads, Hamlet, Village, Town, City, Great city), 6 a herders' camp
# (and a seasonal camp), 7 a band of foragers.
class_name MapSymbols
extends RefCounted

const SIZE := [0.0125, 0.016, 0.021, 0.030, 0.043, 0.058, 0.021, 0.0165]   # symbol height, share of the screen's
const RANGE := [0.045, 0.085, 0.22, 0.75, 2.8, 12.0, 0.16, 0.07]            # camera distance (planet radii) it fades out beyond
const NEAR_KM := [Vector2(0.5, 1.5), Vector2(0.6, 1.8), Vector2(0.8, 2.4), Vector2(1.0, 3.0),
	Vector2(1.2, 3.6), Vector2(1.5, 4.5), Vector2(0.8, 2.4), Vector2(0.6, 1.8)]  # gone at x, whole at y: the roofs take over
# Names show at or below these distances (planet radii), by cell. A village's name waits until the view is near.
const NAME_RANGE := [0.0, 0.0, 0.012, 0.20, 2.8, 12.0, 0.0, 0.0]
const NAME_FONT := [0, 0, 12, 14, 16, 18, 0, 0]
const RANK_WORDS := ["Farmsteads", "Hamlet", "Village", "Town", "City", "Great city"]


# The atlas cell a settlement is drawn with (the shader makes the same choice from the instance data).
static func cell_of(g: Dictionary) -> int:
	var home := int(g.get("home", 3))
	if home == 1:
		return 7
	if home == 2 or int(g.get("way", 1)) == 2:
		return 6
	return clampi(int(g.get("level", 2)), 0, 5)


static func pop_norm(g: Dictionary) -> float:
	return clampf(log(maxf(float(g.get("population", 10.0)), 10.0) / 10.0) / log(10.0) / 4.0, 0.0, 1.0)


# The symbol's height on a screen this tall, in pixels.
static func size_px(g: Dictionary, screen_h: float) -> float:
	return float(SIZE[cell_of(g)]) * lerpf(0.9, 1.14, pop_norm(g)) * screen_h


# Where the symbol is on the screen for a site at `at` (the symbol stands on it: its foot just below the site).
static func screen_rect(at: Vector2, size: float) -> Rect2:
	return Rect2(at + Vector2(-size * 0.5, -size * 0.925), Vector2(size, size))


static func apply(mat: ShaderMaterial, planet_km: float) -> void:
	mat.set_shader_parameter("symbol_atlas", load("res://assets/art/map/settlement_symbols.png"))
	mat.set_shader_parameter("symbol_size", PackedFloat32Array(SIZE))
	mat.set_shader_parameter("symbol_range", PackedFloat32Array(RANGE))
	var near := PackedVector2Array()
	for v: Vector2 in NEAR_KM:
		near.append(v / planet_km)
	mat.set_shader_parameter("symbol_near", near)
