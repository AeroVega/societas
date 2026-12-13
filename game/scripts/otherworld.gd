# Otherworlds: how far a planet strays from Earth, and the strange growths, stones and buildings
# that go with it. A planet's gravity, air, warmth and a sun that never moves (tidal lock) each
# set a trait; `strange` (0 on an Earth-like planet, 1 far from it) sets how much of the land shows
# them. SceneryView swaps trees and rocks, PlacesView homes, granaries, boats and the herds in the
# pens, always in place of a model already placed, so the count of models never changes. The models
# are built by game/assets/art/src/societas_art.py ("Otherworlds", "Livestock").
#
# For a look at the models on any world, the environment variable SOCIETAS_OTHERWORLD overrides
# the planet's traits: a comma list of trait names (low_g, high_g, thick, thin, hot, cold, locked,
# or odd for none in particular), shown at full strangeness. It is read once, at start.
class_name Otherworld
extends RefCounted

const LOW_G := 1
const HIGH_G := 2
const THICK := 4      # thick air
const THIN := 8       # thin air
const HOT := 16
const COLD := 32
const LOCKED := 64    # the sun stands still in the sky
const NAMES := {"low_g": LOW_G, "high_g": HIGH_G, "thick": THICK, "thin": THIN, "hot": HOT, "cold": COLD, "locked": LOCKED}

const EARTH_G := 9.81
const EARTH_T := 14.0
const LEAD_SHARE := 0.5   # of a pick with a lead, the share that goes to the lead

# What each trait grows and builds. Trees are tree families (each with its young, mature and old);
# rocks are variants of "oddrock". A planet draws from the lists of all its traits; one strange in no
# trait in particular draws from ODD.
const TREES := {
	LOW_G: ["tree_spire", "tree_bladder"], HIGH_G: ["tree_cushion", "tree_creeper"],
	THICK: ["tree_parasol", "tree_puffball", "tree_lantern"], THIN: ["tree_crystal", "tree_pipes"],
	HOT: ["tree_pipes", "tree_fan"], COLD: ["tree_crystal", "tree_spire"], LOCKED: ["tree_corkscrew", "tree_fan", "tree_hoop"],
}
const ROCKS := {
	LOW_G: ["pillar", "cairn"], HIGH_G: ["pancake"], THICK: ["honeycomb"], THIN: ["geode"],
	HOT: ["shards"], COLD: ["ice_spire", "geode"], LOCKED: ["ring_arch"],
}
const HUTS := {
	LOW_G: ["hut/stilt_pod"], HIGH_G: ["hut/sunken"], THICK: ["hut/orb"], THIN: ["hut/sunken"],
	HOT: ["hut/shell"], COLD: ["hut/ribcage"], LOCKED: ["hut/ring"],
}
const HOUSES := {
	LOW_G: ["town_house/disc_stack"], HIGH_G: ["town_house/buttress_dome"], THICK: ["town_house/membrane"],
	THIN: ["town_house/cellular"], HOT: ["town_house/chimney_mound"], COLD: ["town_house/helix"], LOCKED: ["town_house/sun_catcher"],
}
const GRANARIES := {
	LOW_G: ["granary/pod_mast"], HIGH_G: ["granary/bunker"], THICK: ["granary/helix_silo"], THIN: ["granary/bunker"],
	HOT: ["granary/helix_silo"], COLD: ["granary/bunker"], LOCKED: ["granary/helix_silo"],
}
const BOATS := {
	LOW_G: ["boats/wing_sail"], HIGH_G: ["boats/disc_raft"], THICK: ["boats/disc_raft"], THIN: ["boats/wing_sail"],
	HOT: ["boats/disc_raft"], COLD: ["boats/wing_sail"], LOCKED: ["boats/wing_sail"],
}
# The beasts a planet's herders keep: stiltbacks high on long legs where gravity is light, low
# shellbacks where it is heavy, floating driftbags on tethers in thick air, deep-chested bellows in
# thin, sail-backed striders in the heat, woolly crawlers in the cold.
const HERDS := {
	LOW_G: ["livestock_pen/stiltbacks"], HIGH_G: ["livestock_pen/shellbacks"], THICK: ["livestock_pen/driftbags"],
	THIN: ["livestock_pen/bellows"], HOT: ["livestock_pen/sailbacks"], COLD: ["livestock_pen/crawlers"],
	LOCKED: ["livestock_pen/sailbacks", "livestock_pen/stiltbacks"],
}
const ODD := {
	"trees": ["tree_lantern", "tree_hoop"], "rocks": ["ring_arch", "cairn"], "huts": ["hut/orb"], "houses": ["town_house/helix"],
	"granaries": ["granary/helix_silo"], "boats": ["boats/wing_sail"], "herds": ["livestock_pen/driftbags"],
}

static var _forced := {}
static var _forced_read := false


# The planet's profile from the sim's state: {"traits": bits, "strange": 0..1}.
static func profile(state: Dictionary) -> Dictionary:
	var forced := _forced_profile()
	if not forced.is_empty():
		return forced
	var g := float((state.get("physics", {}) as Dictionary).get("gravity_ms2", EARTH_G))
	var bar := float((state.get("atmosphere", {}) as Dictionary).get("total_bar", 1.0))
	var t := float((state.get("climate", {}) as Dictionary).get("global_mean_temperature_c", EARTH_T))
	var locked := bool((state.get("params", {}) as Dictionary).get("tidally_locked", false))
	return from_planet(g, bar, t, locked)


# The profile of a planet with gravity `g` (m/s2), air `bar`, mean warmth `t` (C) and a locked sun.
# Each departure from Earth counts once past a margin that Earth-like worlds stay inside.
static func from_planet(g: float, bar: float, t: float, locked: bool) -> Dictionary:
	var dg := clampf((absf(log(maxf(g, 0.1) / EARTH_G)) - 0.1) / 0.4, 0.0, 1.0)
	var dp := clampf((absf(log(maxf(bar, 0.001))) - 0.3) / 0.9, 0.0, 1.0)
	var dt := clampf((absf(t - EARTH_T) - 6.0) / 14.0, 0.0, 1.0)
	var traits := 0
	if dg > 0.25:
		traits |= LOW_G if g < EARTH_G else HIGH_G
	if dp > 0.25:
		traits |= THICK if bar > 1.0 else THIN
	if dt > 0.25:
		traits |= HOT if t > EARTH_T else COLD
	if locked:
		traits |= LOCKED
	# Strangeness only with a trait: a world a little warmer or lighter than Earth stays Earth's.
	var strange := maxf(maxf(dg, dp), maxf(dt, 0.8 if locked else 0.0)) if traits else 0.0
	return {"traits": traits, "strange": strange}


# A short key for the profile, for the views' layout keys: it changes only when a trait does or the
# strangeness moves a quarter, so a slowly warming planet doesn't re-place its land every year.
static func key(p: Dictionary) -> String:
	return "%d:%d" % [int(p.get("traits", 0)), int(round(float(p.get("strange", 0.0)) * 4.0))]


# The models of one kind (`TREES`, `ROCKS`, ...; `odd` the ODD list's name) a profile's traits call for.
static func pick_list(table: Dictionary, odd: String, traits: int) -> Array:
	var out := []
	for bit in table:
		if traits & int(bit):
			for m in table[bit]:
				if not out.has(m):
					out.append(m)
	if out.is_empty():
		out = (ODD[odd] as Array).duplicate()
	return out


# One of them for the draw `r` (0..1), or "" when the draw `s` (0..1) falls past `share` of the
# planet's strangeness. A `lead` (a biome, say) of 0 or more makes one of them the most common
# there, so neighbouring lands differ.
static func pick(table: Dictionary, odd: String, p: Dictionary, share: float, s: float, r: float, lead := -1) -> String:
	var strange := float(p.get("strange", 0.0))
	if strange <= 0.0 or s >= strange * share:
		return ""
	var list := pick_list(table, odd, int(p.get("traits", 0)))
	if lead >= 0 and r < LEAD_SHARE:
		return String(list[lead % list.size()])
	if lead >= 0:
		r = (r - LEAD_SHARE) / (1.0 - LEAD_SHARE)
	return String(list[mini(int(r * list.size()), list.size() - 1)])


static func _forced_profile() -> Dictionary:
	if not _forced_read:
		_forced_read = true
		var v := OS.get_environment("SOCIETAS_OTHERWORLD").strip_edges()
		if v != "":
			var traits := 0
			for name in v.split(",", false):
				traits |= int(NAMES.get(name.strip_edges(), 0))
			_forced = {"traits": traits, "strange": 1.0}
	return _forced
