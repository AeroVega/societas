# Built From Every Age: structures that show how far a people has come, what it builds with, how it
# makes its living and whose ways it follows. Each family (game/assets/art/structures/<family>.glb)
# holds one purpose across the ages; each variant is tagged in CATALOGUE with
#   era       0 foragers, 1 first farmers, 2 bronze and the first cities, 3 iron and the classical
#             age, 4 castles and cathedrals, 5 gunpowder and print, 6 steam and iron, 7 the modern
#             age, 8 glass, steel and the sun
#   purpose   home, work, farm, civic, faith, trade, care, defence, transport, culture
#   economy   the living it serves (forage, herd, fish, farm, craft, trade, industry, rule, ...)
#   style     the building tradition it comes from (northern, steppe, desert, temperate, ...)
#   landmark  one to a town (a bigger triangle budget)
#   waterside drawn with its own river or shore (WATERSIDE): the game sets it only on the water
# and the build adds what it measured: the fixed materials each variant is made of
# (societas_art.MATERIALS, read from its mesh), its footprint and its triangle counts.
# The build writes the catalogue to
# game/assets/art/structures/catalogue.json, so the game can choose by era, purpose and style.
import json
import os

import structures_homes as H
import structures_work as W
import structures_civic as C
import structures_more as M
import structures_world as X
import structures_first as F

FOLDER = "structures"
# Triangle budgets: (LOD0, LOD1) for an ordinary structure and for a landmark (one to a town).
BUDGET = (1000, 350)
LANDMARK_BUDGET = (2600, 800)

ERAS = ["foragers", "first farmers", "bronze and first cities", "iron and classical", "castles and cathedrals",
        "gunpowder and print", "steam and iron", "modern", "glass, steel and sun"]

# Variants drawn with their own stretch of river or shore (a weir, a landing, a mill race, a bridge, a
# quay): on dry ground their water would lie in a field, so the game places them only on the water.
WATERSIDE = {
    "fish_weir", "canoe_landing", "log_bridge", "noria", "sawmill", "shaduf", "watermill", "stone_bridge",
    "canal_warehouses", "houseboat", "rorbu", "shipyard", "container_port", "treadwheel_crane",
}

# family -> [(variant, builder, era, economy, style, landmark)]
CATALOGUE = {
    "dwellings": ("home", [
        ("dugout", H.dugout, 0, "forage", "cold steppe", False),
        ("bone_hut", H.bone_hut, 0, "hunt", "ice age", False),
        ("snow_house", H.snow_house, 0, "hunt", "arctic", False),
        ("reed_house", H.reed_house, 1, "fish", "marsh", False),
        ("sod_house", H.sod_house, 2, "herd", "northern", False),
        ("cob_cottage", H.cob_cottage, 2, "farm", "temperate", False),
        ("stilt_fisher", H.stilt_fisher, 1, "fish", "tropical", False),
        ("courtyard_house", H.courtyard_house, 3, "farm", "mediterranean", False),
        ("insula", H.insula, 3, "trade", "mediterranean", False),
        ("jettied_house", H.jettied_house, 4, "craft", "temperate", False),
        ("merchant_house", H.merchant_house, 5, "trade", "lowland", False),
        ("brick_terrace", H.brick_terrace, 6, "industry", "temperate", False),
        ("tenement", H.tenement, 6, "industry", "city", False),
        ("apartment_block", H.apartment_block, 7, "industry", "modern", False),
        ("suburban_house", H.suburban_house, 7, "trade", "modern", False),
        ("glass_tower", H.glass_tower, 8, "trade", "modern", True),
        ("manor", H.manor, 5, "rule", "temperate", True),
        ("brush_shelter", M.brush_shelter, 0, "forage", "woodland", False),
        ("bark_longhouse", M.bark_longhouse, 1, "farm", "woodland", False),
        ("nomad_camp", M.nomad_camp, 1, "herd", "desert", False),
        ("yurt", X.yurt, 2, "herd", "steppe", False),
        ("cliff_dwelling", M.cliff_dwelling, 2, "farm", "canyon", True),
        ("pueblo", M.pueblo, 2, "farm", "desert", True),
        ("houseboat", M.houseboat, 3, "fish", "river", False),
        ("trullo", M.trullo, 4, "farm", "mediterranean", False),
        ("log_izba", M.log_izba, 4, "farm", "northern", False),
        ("tower_house_mud", M.tower_house_mud, 4, "trade", "mountain desert", False),
        ("chalet", M.chalet, 5, "herd", "alpine", False),
        ("rorbu", M.rorbu, 5, "fish", "northern", False),
        ("tulou", M.tulou, 5, "farm", "east asian", True),
        ("shanty", M.shanty, 7, "industry", "city", False),
        ("container_homes", M.container_homes, 8, "trade", "modern", False),
        ("eco_tower", M.eco_tower, 8, "trade", "modern", True),
        ("arcology", X.arcology, 8, "trade", "modern", True),
        ("windbreak_camp", F.windbreak_camp, 0, "forage", "desert", False),
        ("bark_lean_to", F.bark_lean_to, 0, "forage", "woodland", False),
        ("rock_shelter", F.rock_shelter, 0, "hunt", "upland", False),
        ("cave_dwelling", F.cave_dwelling, 0, "hunt", "mountain", False),
        ("whalebone_house", F.whalebone_house, 0, "fish", "arctic coast", False),
        ("tipi_camp", F.tipi_camp, 0, "hunt", "plains", False),
        ("bark_wigwam", F.bark_wigwam, 0, "forage", "northern woodland", False),
        ("grass_huts", F.grass_huts, 0, "forage", "savanna", False),
        ("tree_house", F.tree_house, 0, "forage", "rainforest", False),
        ("skin_tent", F.skin_tent, 0, "fish", "arctic", False),
        ("pit_house", F.pit_house, 0, "fish", "plateau", False),
    ]),
    "industry": ("work", [
        ("charcoal_clamp", W.charcoal_clamp, 2, "craft", "forest", False),
        ("tannery", W.tannery, 3, "craft", "temperate", False),
        ("smithy_stone", W.smithy_stone, 4, "craft", "temperate", False),
        ("adit_mine", W.adit_mine, 3, "mining", "hill", False),
        ("watermill", W.watermill, 4, "farm", "temperate", False),
        ("post_mill", W.post_mill, 4, "farm", "lowland", False),
        ("tower_mill", W.tower_mill, 5, "farm", "lowland", False),
        ("sawmill", W.sawmill, 5, "timber", "forest", False),
        ("bottle_kiln", W.bottle_kiln, 5, "craft", "temperate", True),
        ("brickworks", W.brickworks, 6, "industry", "temperate", False),
        ("textile_mill", W.textile_mill, 6, "industry", "temperate", True),
        ("pithead", W.pithead, 6, "mining", "temperate", True),
        ("blast_furnace", W.blast_furnace, 6, "industry", "temperate", True),
        ("factory_sawtooth", W.factory_sawtooth, 7, "industry", "modern", True),
        ("oil_pumpjack", W.oil_pumpjack, 7, "mining", "modern", False),
        ("power_station", W.power_station, 7, "industry", "modern", True),
        ("wind_turbine", W.wind_turbine, 8, "industry", "modern", False),
        ("solar_array", W.solar_array, 8, "industry", "modern", False),
        ("fish_smokehouse", M.fish_smokehouse, 2, "fish", "northern", False),
        ("quarry", M.quarry, 3, "mining", "hill", False),
        ("salt_works", M.salt_works, 4, "trade", "coast", False),
        ("dye_works", M.dye_works, 4, "craft", "temperate", False),
        ("shipyard", M.shipyard, 5, "trade", "coast", True),
        ("gasworks", M.gasworks, 6, "industry", "city", True),
        ("knapping_floor", F.knapping_floor, 0, "craft", "any", False),
        ("hide_frames", F.hide_frames, 0, "hunt", "plains", False),
        ("fish_weir", F.fish_weir, 0, "fish", "river", False),
        ("canoe_making", F.canoe_making, 0, "fish", "woodland", False),
        ("ochre_pit", F.ochre_pit, 0, "craft", "upland", False),
    ]),
    "farmsteads": ("farm", [
        ("shaduf", W.shaduf, 2, "farm", "river desert", False),
        ("threshing_floor", W.threshing_floor, 2, "farm", "mediterranean", False),
        ("apiary", W.apiary, 3, "farm", "temperate", False),
        ("noria", W.noria, 3, "farm", "river desert", False),
        ("dovecote", W.dovecote, 4, "rule", "temperate", False),
        ("tithe_barn", W.tithe_barn, 4, "farm", "temperate", True),
        ("oast_house", W.oast_house, 5, "farm", "temperate", False),
        ("red_barn", W.red_barn, 6, "farm", "prairie", False),
        ("dutch_barn", W.dutch_barn, 6, "farm", "temperate", False),
        ("greenhouse", W.greenhouse, 6, "farm", "temperate", False),
        ("windpump", W.windpump, 6, "herd", "prairie", False),
        ("grain_silos", W.grain_silos, 7, "farm", "prairie", False),
        ("dairy_shed", W.dairy_shed, 7, "herd", "modern", False),
        ("terraced_paddies", X.terraced_paddies, 2, "farm", "east asian", False),
        ("winery", M.winery, 3, "farm", "mediterranean", False),
        ("vertical_farm", X.vertical_farm, 8, "farm", "modern", True),
        ("biodome", X.biodome, 8, "farm", "modern", True),
        ("cache_platform", F.cache_platform, 0, "hunt", "northern woodland", False),
        ("acorn_granaries", F.acorn_granaries, 0, "forage", "oak woodland", False),
        ("shell_midden", F.shell_midden, 0, "fish", "coast", False),
        ("earth_ovens", F.earth_ovens, 0, "forage", "plateau", False),
        ("game_drive", F.game_drive, 0, "hunt", "plains", True),
        ("grain_pits", F.grain_pits, 0, "forage", "hill", False),
    ]),
    "civic": ("civic", [
        ("elders_lodge", C.elders_lodge, 1, "rule", "plains", False),
        ("mud_palace", C.mud_palace, 3, "rule", "sahel", True),
        ("town_hall", C.town_hall, 4, "rule", "temperate", True),
        ("guildhall", C.guildhall, 5, "trade", "lowland", True),
        ("palace", C.palace, 5, "rule", "baroque", True),
        ("capitol", C.capitol, 6, "rule", "neoclassical", True),
        ("courthouse", C.courthouse, 6, "rule", "neoclassical", False),
        ("civic_centre", C.civic_centre, 7, "rule", "modern", True),
        ("moorish_palace", X.moorish_palace, 4, "rule", "andalusian", True),
        ("council_longhouse", X.council_longhouse, 2, "rule", "tropical", True),
        ("council_fire", F.council_fire, 0, "rule", "any", True),
    ]),
    "faith": ("faith", [
        ("standing_stones", C.standing_stones, 1, "faith", "megalithic", True),
        ("ziggurat", C.ziggurat, 2, "faith", "river desert", True),
        ("step_pyramid", C.step_pyramid, 3, "faith", "jungle", True),
        ("columned_temple", C.columned_temple, 3, "faith", "classical", True),
        ("stupa", C.stupa, 3, "faith", "south asian", True),
        ("pagoda", C.pagoda, 4, "faith", "east asian", True),
        ("stave_church", C.stave_church, 4, "faith", "northern", False),
        ("chapel", C.chapel, 4, "faith", "temperate", False),
        ("cathedral", C.cathedral, 4, "faith", "gothic", True),
        ("domed_mosque", C.domed_mosque, 4, "faith", "persian", True),
        ("onion_church", C.onion_church, 5, "faith", "eastern", True),
        ("golden_temple", C.golden_temple, 5, "faith", "south asian", True),
        ("modern_church", C.modern_church, 7, "faith", "modern", False),
        ("rock_temple", X.rock_temple, 3, "faith", "desert", True),
        ("shikhara_temple", X.shikhara_temple, 3, "faith", "south asian", True),
        ("shinto_shrine", X.shinto_shrine, 3, "faith", "east asian", False),
        ("monastery", X.monastery, 4, "faith", "temperate", True),
        ("terrace_sanctuary", X.terrace_sanctuary, 2, "faith", "tropical", True),
        ("painted_cave", F.painted_cave, 0, "faith", "upland", True),
        ("skull_shrine", F.skull_shrine, 0, "faith", "northern woodland", False),
        ("scaffold_burial", F.scaffold_burial, 0, "faith", "plains", False),
        ("sacred_tree", F.sacred_tree, 0, "faith", "any", False),
        ("medicine_wheel", F.medicine_wheel, 0, "faith", "plains", True),
    ]),
    "commerce": ("trade", [
        ("market_stalls", C.market_stalls, 2, "trade", "any", False),
        ("trading_post", C.trading_post, 5, "trade", "frontier", False),
        ("covered_bazaar", C.covered_bazaar, 4, "trade", "persian", True),
        ("caravanserai", C.caravanserai, 4, "trade", "desert", True),
        ("tavern", C.tavern, 4, "trade", "temperate", False),
        ("teahouse", C.teahouse, 5, "trade", "east asian", False),
        ("bank", C.bank, 6, "trade", "neoclassical", True),
        ("shopfront_row", C.shopfront_row, 6, "trade", "city", False),
        ("market_hall_iron", C.market_hall_iron, 6, "trade", "city", True),
        ("department_store", C.department_store, 7, "trade", "city", True),
        ("shopping_centre", C.shopping_centre, 8, "trade", "modern", True),
        ("canal_warehouses", X.canal_warehouses, 5, "trade", "lowland", False),
        ("trading_ground", F.trading_ground, 0, "trade", "any", True),
    ]),
    "care": ("care", [
        ("healer_hut", C.healer_hut, 1, "heal", "forest", False),
        ("bathhouse", C.bathhouse, 3, "heal", "classical", True),
        ("library", C.library, 3, "learn", "classical", True),
        ("hospice", C.hospice, 4, "heal", "temperate", True),
        ("academy", C.academy, 5, "learn", "temperate", True),
        ("observatory", C.observatory, 5, "learn", "temperate", False),
        ("lighthouse", C.lighthouse, 5, "sea", "coast", False),
        ("schoolhouse", C.schoolhouse, 6, "learn", "prairie", False),
        ("hospital", C.hospital, 6, "heal", "temperate", True),
        ("modern_hospital", C.modern_hospital, 7, "heal", "modern", True),
        ("school_modern", C.school_modern, 7, "learn", "modern", False),
        ("university", X.university, 5, "learn", "temperate", True),
        ("sweat_lodge", F.sweat_lodge, 0, "heal", "plains", False),
        ("hot_spring", F.hot_spring, 0, "heal", "volcanic", False),
    ]),
    "forts": ("defence", [
        ("ring_fort", C.ring_fort, 2, "war", "temperate", True),
        ("watchtower", C.watchtower, 3, "war", "forest", False),
        ("motte_bailey", C.motte_bailey, 4, "war", "temperate", True),
        ("stone_keep", C.stone_keep, 4, "war", "temperate", True),
        ("castle", C.castle, 4, "war", "temperate", True),
        ("star_fort", C.star_fort, 5, "war", "temperate", True),
        ("martello_tower", C.martello_tower, 6, "war", "coast", False),
        ("barracks", C.barracks, 6, "war", "temperate", True),
        ("bunker", C.bunker, 7, "war", "modern", False),
        ("radar_station", C.radar_station, 8, "war", "modern", True),
        ("city_gate", X.city_gate, 3, "war", "temperate", True),
        ("great_wall", X.great_wall, 3, "war", "east asian", True),
        ("kasbah", X.kasbah, 4, "war", "desert", True),
        ("tenshu", X.tenshu, 5, "war", "east asian", True),
        ("thorn_boma", F.thorn_boma, 0, "war", "savanna", False),
        ("lookout_tree", F.lookout_tree, 0, "war", "woodland", False),
    ]),
    "transport": ("transport", [
        ("aqueduct", X.aqueduct, 3, "rule", "classical", True),
        ("stone_bridge", X.stone_bridge, 4, "trade", "temperate", True),
        ("treadwheel_crane", X.treadwheel_crane, 4, "trade", "coast", False),
        ("railway_station", M.railway_station, 6, "industry", "city", True),
        ("airfield", M.airfield, 7, "trade", "modern", True),
        ("container_port", M.container_port, 8, "trade", "modern", True),
        ("launch_pad", M.launch_pad, 8, "learn", "modern", True),
        ("canoe_landing", F.canoe_landing, 0, "fish", "river", False),
        ("log_bridge", F.log_bridge, 0, "forage", "woodland", False),
        ("trail_cairns", F.trail_cairns, 0, "hunt", "tundra", False),
    ]),
    "culture": ("culture", [
        ("amphitheatre", X.amphitheatre, 3, "rule", "classical", True),
        ("timber_theatre", X.timber_theatre, 5, "trade", "temperate", True),
        ("museum", X.museum, 6, "learn", "neoclassical", True),
        ("stadium", X.stadium, 7, "industry", "modern", True),
        ("opera_house", X.opera_house, 7, "trade", "modern", True),
        ("ball_court", X.ball_court, 2, "rule", "tropical", True),
        ("dance_ground", F.dance_ground, 0, "faith", "any", True),
    ]),
}


def families():
    # For societas_art._families(): name -> (folder, [(variant, fn)], None).
    return {name: (FOLDER, [(v[0], v[1]) for v in vs], None) for name, (_, vs) in CATALOGUE.items()}


def check_budget(family, counts):
    # Raises when a variant is over its budget, before anything is written.
    if family not in CATALOGUE:
        return
    over = []
    for v in CATALOGUE[family][1]:
        lim = LANDMARK_BUDGET if v[5] else BUDGET
        for i, lod in enumerate(("LOD0", "LOD1")):
            n = counts.get("%s_%s" % (v[0], lod), 0)
            if n > lim[i]:
                over.append("%s/%s %s: %d > %d" % (family, v[0], lod, n, lim[i]))
    if over:
        raise ValueError("over the triangle budget: " + "; ".join(over))


def write_catalogue(root, measured=None):
    # measured: family -> {variant: {"tris": [LOD0, LOD1], "size": [x, y, z], "materials": [...]}} from the
    # build (kept from the last catalogue when absent).
    unknown = WATERSIDE - {v[0] for _, vs in CATALOGUE.values() for v in vs}
    if unknown:
        raise ValueError("WATERSIDE names no variant: " + ", ".join(sorted(unknown)))
    path = os.path.join(root, FOLDER, "catalogue.json")
    old = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            old = json.load(f).get("families", {})
    out = {}
    for name, (purpose, vs) in CATALOGUE.items():
        fam = {}
        for vname, _, era, economy, style, landmark in vs:
            entry = {"era": era, "purpose": purpose, "economy": economy, "style": style, "landmark": landmark,
                     "waterside": vname in WATERSIDE}
            m = (measured or {}).get(name, {}).get(vname) or old.get(name, {}).get(vname, {})
            for k in ("materials", "tris", "size"):
                if k in m:
                    entry[k] = m[k]
            fam[vname] = entry
        out[name] = fam
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"eras": ERAS, "families": out}, f, indent=1, sort_keys=True)
        f.write("\n")
    return path
