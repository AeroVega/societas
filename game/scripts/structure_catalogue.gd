# Built From Every Age: the structures library (game/assets/art/structures, made by
# game/assets/art/src/structures.py) as the places layout reads it. catalogue.json tags each
# variant with its era (0 foragers .. 8 glass, steel and sun), purpose (home, work, farm, civic,
# faith, trade, care, defence, transport, culture), the economy it serves, the building tradition
# it comes from (its style), whether it is a landmark (one to a town), whether it brings its own
# river or shore (waterside) and its measured footprint. pick() chooses a variant for a purpose at
# an era, preferring the styles a village's land calls for and the economies it lives by.
# Loaded once on the main thread (load_catalogue); read-only after, so the layout jobs may use it.
class_name StructureCatalogue
extends RefCounted

const PATH := "res://assets/art/structures/catalogue.json"
const FAMILIES := ["dwellings", "industry", "farmsteads", "civic", "faith", "commerce", "care", "forts", "transport", "culture"]
# Families whose variants stand among the homes (the building draw band); the rest draw as landmarks.
const BUILDING_FAMILIES := ["dwellings", "industry", "farmsteads"]
const ERA_COUNT := 9

# The traditions a land calls for, by biome (climate.h). Several to a land, so peoples on the same
# land can follow different ones; "any" suits every land but less than a land's own.
const BIOME_STYLES := {
	3: ["arctic", "arctic coast", "tundra", "ice age"],
	4: ["northern woodland", "northern", "woodland", "forest"],
	5: ["cold steppe", "steppe", "mountain desert", "ice age"],
	6: ["steppe", "cold steppe", "desert", "plateau"],
	7: ["plains", "steppe", "prairie", "megalithic"],
	8: ["temperate", "woodland", "forest", "oak woodland", "megalithic", "gothic", "lowland"],
	9: ["northern woodland", "woodland", "forest", "northern", "temperate"],
	10: ["desert", "river desert", "sahel", "canyon", "persian", "mountain desert"],
	11: ["mediterranean", "classical", "oak woodland", "andalusian", "hill"],
	12: ["savanna", "sahel", "plains"],
	13: ["jungle", "south asian", "tropical", "east asian"],
	14: ["rainforest", "tropical", "jungle"],
}
const UPLAND_M := 350.0              # a village above this keeps the hill traditions too
const MOUNTAIN_M := 900.0            # and above this the mountain's
const STYLE_SCORE := 4
const ANY_SCORE := 1
const ECONOMY_SCORE := 2

static var _by_purpose := {}         # purpose -> [{key, era, style, economy, landmark, waterside, extent}]
static var _extent := {}             # "family/variant" -> its larger footprint side, metres
static var _loaded := false


static func load_catalogue() -> void:
	if _loaded:
		return
	_loaded = true
	if not FileAccess.file_exists(PATH):
		push_warning("structures: no %s" % PATH)
		return
	var data: Variant = JSON.parse_string(FileAccess.get_file_as_string(PATH))
	if not (data is Dictionary) or not (data.get("families") is Dictionary):
		push_warning("structures: %s is not a catalogue" % PATH)
		return
	var fams: Dictionary = data["families"]
	for fam in fams:
		if not FAMILIES.has(fam):
			push_warning("structures: family %s is not in StructureCatalogue.FAMILIES" % fam)
			continue
		var vs: Variant = fams[fam]
		if not (vs is Dictionary):
			continue
		for v in vs:
			var e: Variant = vs[v]
			if not (e is Dictionary):
				continue
			var size: Array = e.get("size", [10.0, 10.0, 5.0])
			var key := "%s/%s" % [fam, v]
			var entry := {"key": key, "era": clampi(int(e.get("era", 0)), 0, ERA_COUNT - 1), "style": String(e.get("style", "any")),
				"economy": String(e.get("economy", "")), "landmark": bool(e.get("landmark", false)),
				"waterside": bool(e.get("waterside", false)),
				"extent": maxf(float(size[0]), float(size[1])) if size.size() >= 2 else 10.0}
			var purpose := String(e.get("purpose", ""))
			if not _by_purpose.has(purpose):
				_by_purpose[purpose] = []
			(_by_purpose[purpose] as Array).append(entry)
			_extent[key] = entry["extent"]
	# The pick walks each purpose's variants in one order, whatever order the file lists them in.
	for purpose in _by_purpose:
		(_by_purpose[purpose] as Array).sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return String(a.key) < String(b.key))


static func entries(purpose: String) -> Array:
	load_catalogue()
	return _by_purpose.get(purpose, [])


# The larger side of a variant's footprint, metres (0 when unknown).
static func extent_m(key: String) -> float:
	load_catalogue()
	return float(_extent.get(key, 0.0))


# The traditions a village's land calls for: its biome's, and the hills' and mountains' by its height.
static func styles_for(biome: int, height_m: float) -> Array:
	var out: Array = (BIOME_STYLES.get(biome, BIOME_STYLES[8]) as Array).duplicate()
	if height_m > UPLAND_M:
		out.append_array(["upland", "hill", "plateau"])
	if height_m > MOUNTAIN_M:
		out.append("mountain")
	return out


# A variant for `purpose` at `era`, or "" when none suits. The nearest era at or below `era` (and not
# below `min_era`) that has a suitable variant is used, so a people shows the newest work it can. A variant suits when its style
# is one of `styles` (or "any"), or, unless `need_style`, when it serves one of `economies`. Among the
# suitable ones of that era, `r` (0..1, the people's or the place's own hash) draws one, weighted by the
# square of its score (style, then economy), so a land's own traditions lead and others still appear.
# Waterside variants, landmarks unless `landmark_ok`, and variants wider than `max_m` (when > 0) are left out.
static func pick(purpose: String, era: int, styles: Array, economies: Array, r: float, landmark_ok: bool,
		need_style: bool, max_m := 0.0, min_era := 0) -> String:
	var list := entries(purpose)
	for e in range(clampi(era, 0, ERA_COUNT - 1), clampi(min_era, 0, ERA_COUNT - 1) - 1, -1):
		var keys: Array[String] = []
		var weights: Array[float] = []
		var total := 0.0
		for v in list:
			if int(v.era) != e or v.waterside or (v.landmark and not landmark_ok) or (max_m > 0.0 and float(v.extent) > max_m):
				continue
			var score := STYLE_SCORE if styles.has(v.style) else (ANY_SCORE if v.style == "any" else 0)
			if need_style and score == 0:
				continue
			if economies.has(v.economy):
				score += ECONOMY_SCORE
			if score == 0:
				continue
			keys.append(String(v.key))
			weights.append(float(score * score))
			total += float(score * score)
		if keys.is_empty():
			continue
		var at := clampf(r, 0.0, 0.999999) * total
		for i in keys.size():
			at -= weights[i]
			if at < 0.0:
				return keys[i]
		return keys[keys.size() - 1]
	return ""
