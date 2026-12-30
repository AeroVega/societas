# Curated ready-made world ("A World to Begin With") for newcomers.
# Uses stock SimCore rules and Earth-like presets on a vetted reproducible seed
# so the world continues as an ordinary Chronicles campaign with genuine
# simulated outcomes, independent civilizations, and standard saves.
class_name CuratedWorld
extends RefCounted

const TITLE := "A World to Begin With"
const SEED := 7
const START_MODE := "seeded"
const PRESETS := {}
const DEFAULT_SPECIES := "Kalen"

const DESCRIPTION := "A ready-made, living Earth-like world with varied coastlines, river valleys, and young communities facing real choices right away. Plays as a full Chronicles campaign with genuine simulated outcomes, independent civilizations, and ordinary saves."

const SUMMARY_FACTS := [
	["World", "Reproducible Earth-like planet · Seed 7"],
	["Starting era", "Chronicles, Year 1 · forest, river valley, and coast"],
	["Quick entry", "Jumps straight into play (skips formation and Age of Life films)"],
]


static func config(species_name := DEFAULT_SPECIES) -> Dictionary:
	var clean := species_name.strip_edges()
	if clean == "":
		clean = DEFAULT_SPECIES
	return {
		"seed": SEED,
		"start_mode": START_MODE,
		"presets": PRESETS.duplicate(),
		"developer_mode": Game.dev("dev_engine_ranges"),
		"curated": true,
		"species_name": clean,
	}
