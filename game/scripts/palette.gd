# The one palette: every overlay colour, read by the globe shaders (as
# uniforms, see Palette.apply) and by the legends. Change a colour here and
# both follow.
class_name Palette
extends RefCounted

const TEMPERATURE_STOPS := [-45.0, -25.0, -10.0, 0.0, 10.0, 20.0, 30.0, 42.0]
const TEMPERATURE_COLORS := [Color(0.20, 0.10, 0.42), Color(0.17, 0.33, 0.72), Color(0.45, 0.68, 0.88),
	Color(0.93, 0.95, 0.95), Color(0.98, 0.86, 0.48), Color(0.95, 0.58, 0.22), Color(0.80, 0.22, 0.13),
	Color(0.45, 0.05, 0.10)]

const RAIN_STOPS := [0.0, 150.0, 400.0, 800.0, 1400.0, 2200.0, 3500.0, 6000.0]
const RAIN_COLORS := [Color(0.78, 0.62, 0.42), Color(0.88, 0.80, 0.56), Color(0.80, 0.86, 0.55),
	Color(0.55, 0.76, 0.45), Color(0.27, 0.62, 0.42), Color(0.14, 0.50, 0.58), Color(0.12, 0.32, 0.62),
	Color(0.16, 0.14, 0.50)]

# Potential biomes, in the core's order (biome_name).
const BIOME_COLORS := [Color(0.16, 0.32, 0.55), Color(0.84, 0.91, 0.96), Color(0.96, 0.97, 1.00),
	Color(0.62, 0.66, 0.58), Color(0.24, 0.42, 0.34), Color(0.66, 0.62, 0.55), Color(0.82, 0.74, 0.55),
	Color(0.72, 0.77, 0.43), Color(0.31, 0.56, 0.29), Color(0.15, 0.45, 0.33), Color(0.93, 0.80, 0.52),
	Color(0.76, 0.68, 0.40), Color(0.78, 0.73, 0.33), Color(0.42, 0.62, 0.22), Color(0.10, 0.42, 0.16)]

# True colour: a lifeless world as an astronaut would see it. Bare rock from
# pale beige (dry) to dark basalt (wet), greyer and paler with height; snow
# and ice; sea by depth. Green is reserved for life: no entry here may have
# a green hue (checked by the smoke test).
const TRUE_COLOUR := {
	"rock_dry": Color(0.72, 0.62, 0.47),
	"rock_wet": Color(0.38, 0.34, 0.30),
	"rock_high": Color(0.54, 0.50, 0.46),
	"rock_peak": Color(0.76, 0.74, 0.72),
	"snow": Color(0.95, 0.96, 0.98),
	"sea_shallow": Color(0.30, 0.52, 0.64),
	"sea_deep": Color(0.06, 0.16, 0.34),
	"sea_ice": Color(0.86, 0.92, 0.97),
}

# Life in True colour (sprint 5): drawn only where the simulation's history
# says life has arrived (texture F), never before. Plants by the climate,
# from forest to grass, scrub and tundra; sea life as a faint teal in
# productive water.
const LIFE_COLOUR := {
	"forest": Color(0.10, 0.23, 0.09),
	"grass": Color(0.34, 0.46, 0.17),
	"dry": Color(0.50, 0.50, 0.27),
	"tundra": Color(0.38, 0.40, 0.28),
	"sea": Color(0.07, 0.40, 0.34),
}

const WIND := {
	"sea": Color(0.20, 0.24, 0.30),
	"land": Color(0.34, 0.32, 0.30),
	"easterly": Color(0.25, 0.65, 0.70),
	"westerly": Color(0.90, 0.58, 0.30),
}

const ICE := {
	"sea": Color(0.09, 0.15, 0.26),
	"land": Color(0.30, 0.28, 0.26),
	"ice": Color(0.96, 0.98, 1.00),
}

const LIFE_RING := Color(0.62, 1.00, 0.72)

# Ocean currents: the sea by the heat its current brings, warm red-orange to
# cold blue, over a calm slate; land dimmed so the sea leads.
const CURRENTS := {
	"warm": Color(0.93, 0.42, 0.20),
	"cold": Color(0.22, 0.52, 0.92),
	"calm": Color(0.11, 0.16, 0.24),
	"land": Color(0.40, 0.39, 0.37),
}

# A people's colour on the map: their land, chip and card, and the Peoples view.
const PEOPLE := [Color(0.95, 0.76, 0.31), Color(0.31, 0.77, 0.85), Color(0.84, 0.36, 0.69), Color(0.91, 0.45, 0.23),
	Color(0.61, 0.48, 0.85), Color(0.50, 0.70, 1.0), Color(1.0, 0.56, 0.64), Color(0.85, 0.70, 0.55),
	Color(0.25, 0.75, 0.62), Color(0.80, 0.80, 0.35), Color(0.65, 0.65, 0.70), Color(0.95, 0.55, 0.40)]

# A Ledger for a Growing World: Part 2's society views (Globe.SOCIETY_VIEWS,
# sim/ledger.h). Each view reads a five-colour ramp for its value and a list
# of kinds for its categories; the legends read the same entries. Land a
# people uses with nothing to show is SOCIETY_LAND, unknown land and sea stay
# as the knowledge layer draws them.
const SOCIETY_LAND := Color(0.34, 0.34, 0.33)
const GOOD_KINDS := ["food", "salt", "timber, fibre and wool", "metals and ores", "guano"]
# sim/economy.h's goods, in its order, by the kind the trade view colours them.
const GOOD_KIND_OF := [0, 0, 0, 1, 2, 2, 3, 3, 4, 3, 3, 3, 3, 3, 2, 0, 3, 3, 3, 3, 2]
const SOCIETY := {
	"population": {"ramp": [Color(0.42, 0.40, 0.36), Color(0.93, 0.86, 0.52), Color(0.95, 0.60, 0.25),
		Color(0.80, 0.22, 0.20), Color(0.38, 0.08, 0.30)]},
	"settlements": {"kinds": [Color(0.55, 0.52, 0.45), Color(0.70, 0.66, 0.52), Color(0.86, 0.80, 0.55),
		Color(0.97, 0.72, 0.30), Color(0.95, 0.42, 0.20), Color(0.98, 0.95, 0.88)]},
	"trade": {"ramp": [Color(0.40, 0.40, 0.40), Color(0.55, 0.55, 0.52), Color(0.75, 0.73, 0.66),
		Color(0.92, 0.90, 0.82), Color(1.0, 1.0, 0.96)],
		"kinds": [Color(0.95, 0.80, 0.30), Color(0.92, 0.95, 0.98), Color(0.45, 0.80, 0.42),
			Color(0.90, 0.50, 0.30), Color(0.70, 0.55, 0.95)]},
	"food": {"ramp": [Color(0.70, 0.12, 0.10), Color(0.93, 0.48, 0.20), Color(0.95, 0.85, 0.45),
		Color(0.55, 0.78, 0.45), Color(0.20, 0.55, 0.55)]},
	"capabilities": {"ramp": [Color(0.40, 0.36, 0.50), Color(0.36, 0.50, 0.80), Color(0.30, 0.68, 0.70),
		Color(0.70, 0.86, 0.50), Color(0.99, 0.92, 0.55)]},
	"beliefs": {"kinds": [Color(0.30, 0.62, 0.90), Color(0.88, 0.70, 0.30), Color(0.45, 0.80, 0.50), Color(0.82, 0.30, 0.30)]},
	"conflict": {"kinds": [Color(0.86, 0.14, 0.12), Color(1.0, 0.55, 0.22), Color(0.98, 0.86, 0.35)]},
	# Living Resources: each kind, in sim/living.h's order (cool-country grain, hot-country grain,
	# marsh grain, root crop, hill flock, great grazer, cold-country herd, cool-country fibre,
	# hot-country fibre, garden plants).
	"crops": {"kinds": [Color(0.95, 0.80, 0.34), Color(0.93, 0.50, 0.22), Color(0.32, 0.76, 0.62), Color(0.66, 0.42, 0.80),
		Color(0.90, 0.88, 0.82), Color(0.52, 0.30, 0.18), Color(0.55, 0.74, 0.95), Color(0.36, 0.46, 0.92),
		Color(0.95, 0.60, 0.72), Color(0.56, 0.62, 0.36)]},
}
const SOCIETY_KEYS := ["population", "peoples", "settlements", "trade", "food", "capabilities", "beliefs", "speech", "conflict", "crops"]


# The society view's colours for view v (Globe.SOCIETY_VIEWS order), on a globe material.
static func apply_society(m: ShaderMaterial, v: int) -> void:
	var entry: Dictionary = SOCIETY.get(SOCIETY_KEYS[clampi(v, 0, SOCIETY_KEYS.size() - 1)], {})
	var ramp: Array = entry.get("ramp", [SOCIETY_LAND, SOCIETY_LAND, SOCIETY_LAND, SOCIETY_LAND, SOCIETY_LAND])
	var kinds: Array = entry.get("kinds", [])
	var k16 := PackedColorArray()
	for i in 16:
		k16.append(kinds[i] if i < kinds.size() else SOCIETY_LAND)
	m.set_shader_parameter("society_ramp", PackedColorArray(ramp))
	m.set_shader_parameter("society_kinds", k16)


# Sets every palette uniform on a globe material.
static func apply(m: ShaderMaterial) -> void:
	m.set_shader_parameter("temp_stops", PackedFloat32Array(TEMPERATURE_STOPS))
	m.set_shader_parameter("temp_colors", PackedColorArray(TEMPERATURE_COLORS))
	m.set_shader_parameter("rain_stops", PackedFloat32Array(RAIN_STOPS))
	m.set_shader_parameter("rain_colors", PackedColorArray(RAIN_COLORS))
	m.set_shader_parameter("biome_colors", PackedColorArray(BIOME_COLORS))
	for key in TRUE_COLOUR:
		m.set_shader_parameter("tc_" + key, TRUE_COLOUR[key])
	for key in LIFE_COLOUR:
		m.set_shader_parameter("life_" + key, LIFE_COLOUR[key])
	for key in WIND:
		m.set_shader_parameter("wind_" + key, WIND[key])
	for key in ICE:
		m.set_shader_parameter("ice_" + key, ICE[key])
	m.set_shader_parameter("life_ring", LIFE_RING)
	for key in CURRENTS:
		m.set_shader_parameter("current_" + key, CURRENTS[key])
	m.set_shader_parameter("people_colors", PackedColorArray(PEOPLE))
	m.set_shader_parameter("society_land", SOCIETY_LAND)
	var goods := PackedInt32Array(GOOD_KIND_OF)
	m.set_shader_parameter("good_kind_of", goods)


# True colour entries with a green hue (70 to 170 degrees) and visible
# saturation: must stay empty until a life field exists.
static func greens_in_true_colour() -> Array:
	var out := []
	for key in TRUE_COLOUR:
		var c: Color = TRUE_COLOUR[key]
		var hue := c.h * 360.0
		if c.s > 0.08 and hue >= 70.0 and hue <= 170.0:
			out.append(key)
	return out
