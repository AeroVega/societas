# Sprint 13: the scenery's colours. Every scenery mesh (game/assets/art)
# paints its corners with a palette slot, not a colour; this table gives
# each slot its colour per biome (the rows are the core's biomes, in
# `classify_biome`'s order, so one mesh serves every biome). The scenery
# shader reads the table as a 16 x 16 texture: x the slot, y the biome.
class_name SceneryPalette
extends RefCounted

# The slots, as the meshes' generator names them (game/assets/art/src/societas_art.py).
enum { BARK, LEAF, LEAF2, STONE, ROCK, TIMBER, THATCH, DAUB, SOIL, CROP, GRAIN, ROPE, CLOTH, CHAR, MOSS, PAINT }

# The core's biomes (sim/core climate.h `Biome`), by row.
const BIOMES := ["Ocean", "Sea ice", "Ice sheet", "Tundra", "Boreal forest", "Cold desert", "Temperate desert",
	"Grassland", "Temperate forest", "Temperate rainforest", "Hot desert", "Shrubland", "Savanna",
	"Seasonal forest", "Tropical rainforest"]

# The temperate defaults (sRGB). Leaves sit near the terrain's own forest
# and grass colours (palette.gd LIFE_COLOUR) so trees stand in their land.
const BASE := [
	Color(0.30, 0.22, 0.15),  # bark
	Color(0.20, 0.36, 0.14),  # leaf
	Color(0.31, 0.45, 0.17),  # leaf2
	Color(0.66, 0.63, 0.57),  # stone (dressed, walls)
	Color(0.44, 0.42, 0.39),  # rock (boulders, slate)
	Color(0.52, 0.38, 0.24),  # timber
	Color(0.70, 0.58, 0.34),  # thatch
	Color(0.80, 0.73, 0.59),  # daub
	Color(0.44, 0.34, 0.24),  # soil
	Color(0.42, 0.53, 0.20),  # crop
	Color(0.86, 0.73, 0.38),  # grain
	Color(0.73, 0.62, 0.43),  # rope, basketry
	Color(0.91, 0.87, 0.76),  # cloth, sails
	Color(0.12, 0.10, 0.09),  # char, door openings
	Color(0.34, 0.43, 0.20),  # moss, grown-over ground
	Color(0.66, 0.25, 0.17),  # paint (red ochre)
]

# Per biome, the slots that differ from BASE.
const OVERRIDES := {
	2: {LEAF: Color(0.70, 0.74, 0.72), LEAF2: Color(0.78, 0.80, 0.80), SOIL: Color(0.60, 0.62, 0.64), MOSS: Color(0.70, 0.72, 0.70)},
	3: {LEAF: Color(0.22, 0.28, 0.16), LEAF2: Color(0.40, 0.40, 0.24), MOSS: Color(0.46, 0.46, 0.30), THATCH: Color(0.55, 0.50, 0.40),
		TIMBER: Color(0.42, 0.34, 0.27), SOIL: Color(0.36, 0.32, 0.26), ROCK: Color(0.40, 0.40, 0.40)},
	4: {LEAF: Color(0.15, 0.31, 0.19), LEAF2: Color(0.23, 0.39, 0.21), BARK: Color(0.26, 0.19, 0.14), TIMBER: Color(0.40, 0.30, 0.21),
		THATCH: Color(0.46, 0.40, 0.30), DAUB: Color(0.62, 0.55, 0.45), MOSS: Color(0.26, 0.36, 0.20)},
	5: {LEAF: Color(0.36, 0.38, 0.24), LEAF2: Color(0.48, 0.46, 0.32), SOIL: Color(0.56, 0.50, 0.42), DAUB: Color(0.70, 0.64, 0.54),
		THATCH: Color(0.62, 0.56, 0.42), MOSS: Color(0.50, 0.48, 0.36)},
	6: {LEAF: Color(0.42, 0.44, 0.24), LEAF2: Color(0.56, 0.52, 0.30), SOIL: Color(0.68, 0.56, 0.40), DAUB: Color(0.82, 0.70, 0.52),
		STONE: Color(0.76, 0.66, 0.52), THATCH: Color(0.76, 0.64, 0.40), MOSS: Color(0.58, 0.54, 0.34)},
	7: {LEAF: Color(0.24, 0.36, 0.14), LEAF2: Color(0.40, 0.48, 0.18), MOSS: Color(0.44, 0.50, 0.22)},
	8: {},
	9: {LEAF: Color(0.12, 0.31, 0.15), LEAF2: Color(0.20, 0.40, 0.17), BARK: Color(0.24, 0.20, 0.15), MOSS: Color(0.22, 0.38, 0.16),
		TIMBER: Color(0.40, 0.30, 0.21)},
	10: {LEAF: Color(0.40, 0.42, 0.22), LEAF2: Color(0.58, 0.54, 0.30), SOIL: Color(0.80, 0.64, 0.42), DAUB: Color(0.86, 0.70, 0.50),
		STONE: Color(0.84, 0.70, 0.52), ROCK: Color(0.62, 0.48, 0.36), THATCH: Color(0.80, 0.66, 0.40), MOSS: Color(0.62, 0.56, 0.34)},
	11: {LEAF: Color(0.30, 0.36, 0.18), LEAF2: Color(0.46, 0.48, 0.24), SOIL: Color(0.62, 0.48, 0.32), DAUB: Color(0.84, 0.68, 0.50),
		MOSS: Color(0.50, 0.50, 0.28)},
	12: {LEAF: Color(0.30, 0.38, 0.14), LEAF2: Color(0.52, 0.52, 0.22), SOIL: Color(0.62, 0.42, 0.28), DAUB: Color(0.78, 0.58, 0.40),
		THATCH: Color(0.78, 0.64, 0.36), MOSS: Color(0.56, 0.54, 0.26)},
	13: {LEAF: Color(0.15, 0.32, 0.11), LEAF2: Color(0.30, 0.44, 0.14), SOIL: Color(0.52, 0.34, 0.22), DAUB: Color(0.76, 0.56, 0.40)},
	14: {LEAF: Color(0.10, 0.33, 0.12), LEAF2: Color(0.18, 0.43, 0.14), BARK: Color(0.36, 0.30, 0.22), SOIL: Color(0.46, 0.28, 0.18),
		DAUB: Color(0.72, 0.52, 0.36), THATCH: Color(0.62, 0.52, 0.28), MOSS: Color(0.18, 0.40, 0.14)},
}


static func colour(biome: int, slot: int) -> Color:
	var o: Dictionary = OVERRIDES.get(biome, {})
	return o.get(slot, BASE[slot])


# The table as a texture: 16 slots across, a row per biome (rows 15 and up repeat the temperate one).
static func texture() -> ImageTexture:
	var img := Image.create(16, 16, false, Image.FORMAT_RGBA8)
	for y in 16:
		for x in 16:
			img.set_pixel(x, y, colour(y if y < BIOMES.size() else 8, x))
	return ImageTexture.create_from_image(img)
