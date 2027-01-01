# What stands in a place: its plan's plots, yards and streets (SimCore.town_plan, sim/town_plan.h) dressed
# for the people who live there. The plan says where, from the land and the water, and in what order; this
# says what, from the state the snapshot carries: how many live there, what they farm, keep and make, what
# they know, and how their people build.
#
# A plot keeps its number for good, so what stands on it is drawn from that number: a home stays the same
# home while the place grows round it, and is rebuilt only when the place's own means change. A place that
# shrinks empties from its youngest plots, which are left to fall in.
#
# Two layers share the plan. The far one is laid out for every place in the detailed region (the civic
# centre, the oldest homes, the yards at work). The near one (`near`) adds every other home, garden, wall,
# tree and lane once the camera is low enough to see a roof, and the outlying hamlets with them.
class_name TownDresser
extends RefCounted

enum Kind { HOME, INFILL, BACKLAND, YARD, COMPOUND }
const STRIDE := 7                   # numbers a plot (SimCore::town_plan)
const ON_SQUARE := 8
const ON_MAIN := 16
const BY_WATER := 32
const M := PlacesView.PLAN_PER_M    # layout units a metre
const PLOT_WIDTH := 11.0            # town_plan::kPlotWidth
const PLOT_DEPTH := 13.0            # town_plan::kPlotDepth
const YARD_DEPTH := 24.0
const COMPOUND_DEPTH := 42.0
const YARD_FIT_M := 22.0            # a work no wider than this fits a yard; a larger one takes a compound
const SQUARE_EDGE_M := 19.5         # what is set up round the square stands this far from its middle
const FAR_ROWS := [24, 46, 76]      # the homes of a town, a city and a great city drawn from afar
const WALL_HOMES := [12, 30, 75, 180, 420]   # a wall is built round this many homes, and again when the place outgrows it
const WALL_OFF_M := 13.0
const RUN := 6.0                    # one fence or wall model's length (settlement_kit.py)
const OF_THE_FIELDS := ["farmsteads/terraced_paddies"]   # a hillside's, not a street's: the fields paint their own
const ARRIVAL := ["work", "farm", "care", "faith", "civic", "trade", "culture", "defence"]   # the order a place comes to its works

var pv: PlacesView
var g: Dictionary
var plan: Dictionary
var c: Vector3
var f: Array
var unit: float
var biome: int
var id: int
var cell: int
var pid: int
var seed0: int                      # the place's own, for its hashes
var outlying: int                   # -1: the district's main place
var near := false                   # everything put down belongs to the near layer
var level: int
var pop: float
var pop_tier: int
var home_tier: int
var craft: int
var era: int
var styles: Array
var way: int
var wall: int
var gable: bool
var short_of_timber: bool
var empty: bool
var farming: bool
var used: int                       # the practices in use
var flags: float
var height_m: float
var homes: PackedFloat32Array
var yards: PackedFloat32Array
var compounds: PackedFloat32Array
var lived: int
var age: float
var front: int                      # Waterfront: 0 none, 1 a river, 2 a shore
var out: Array = []                 # [chunk, Item]
var chunk_of: Callable              # the chunk a spot (metres) belongs to
var afloat: Array = []              # [chunk, Item] in the water or over its edge (PlacesView._afloat)
var runs: Array = []                # [model, from, to, its length] in metres: fences and walls (PlacesView._lay_runs)
var paths: Array = []               # [points in metres, rank]: ways the plan has no street for
var closes: PackedFloat32Array      # the plots kept for later homes: gardens and paddocks until then
var activity: Dictionary = {}
var yard_uses: Array = []           # [what, argument] by yard
var compound_uses: Array = []       # model keys by compound
var hurt := {}                      # home -> which of SceneryAssets.STATES the last storm left it in (_storm_hurt)
var _plot_at := {}                  # home by 6 m square, for its neighbours


func _init(view: PlacesView, group: Dictionary, town: Dictionary, k: int, ground_biome: int, ground_h: float) -> void:
	pv = view
	g = group
	plan = town
	outlying = k
	c = town.site
	f = RegionView.frame_at(c)
	unit = pv._ctx["unit"]
	biome = ground_biome
	height_m = ground_h
	id = int(g["id"])
	cell = int(g["cell"])
	pid = int(g.get("people", -1))
	seed0 = cell * 64 + k + 1
	pop = float(town.people)
	level = clampi(int(g.get("level", 2)), 0, 5) if k < 0 else 0
	pop_tier = PlacesView._pop_tier({"population": pop})
	home_tier = maxi(level, pop_tier)
	craft = PlacesView.craft_tier(g)
	era = PlacesView.era_of(g)
	styles = StructureCatalogue.styles_for(biome, ground_h)
	way = clampi(int(g.get("way", 0)), 0, 2)
	wall = pv._ctx.look.wall_kind(pid)
	gable = pv._ctx.look.roof_form(pid) == PeopleLook.Roof.GABLE
	used = int(g.get("practices", 0))
	short_of_timber = int(g.get("stone", 0)) != 0 or (used & (1 << PlacesView.MASONRY)) != 0
	empty = float(g.get("stores_years", 1.0)) < 0.08
	farming = bool(g.get("farming", false)) or way == 1
	flags = PlacesView.FOOD | (PlacesView.INHABITED if g.get("hearth", false) else 0)
	homes = town.homes
	yards = town.yards
	compounds = town.compounds
	closes = town.closes
	lived = int(town.lived)
	age = float(town.age)
	front = int(town.front)
	_storm_hurt()


func _h(k: int, salt: int) -> float:
	return PlacesView._hash(seed0, k * 1009 + salt)


# Puts a model down `x`, `y` metres east and north of the site, its door toward `face` (radians from east to north).
func put(key: String, x: float, y: float, face: float, s: float, salt: int, fl := 0.0) -> PlacesView.Item:
	var it := pv._item(key, c, f, x * M, y * M, unit * s, face, cell, biome, seed0 * 31 + salt, fl)
	it.face = pv._offset(c, f, (x + cos(face) * 4000.0) * M, (y + sin(face) * 4000.0) * M)
	it.row = true   # the plan keeps plots apart: a turned building claims only its middle (PlacesView._on_land)
	it.near = near
	out.append([chunk_of.call(x, y), it])
	return it


# A spot of a plot: `u` metres along its street, `v` back from its middle.
static func _at(plots: PackedFloat32Array, i: int, u: float, v: float) -> Vector2:
	var o := i * STRIDE
	var a := plots[o + 2]
	return Vector2(plots[o] - sin(a) * u - cos(a) * v, plots[o + 1] + cos(a) * u - sin(a) * v)


# --- Homes ----------------------------------------------------------------------------

# The homes the last storm opened (sim/street_life.h, storm_homes: their share, the seasons since, the storm). The
# storm picks the same ones every time; each is put right at its own pace: all torn in the first season, most under
# repair in the second, all but a few closed again by the fourth. After a year the roofs are whole.
func _storm_hurt() -> void:
	var storm: Vector3 = g.get("storm_homes", Vector3.ZERO)
	if storm.x <= 0.0:
		return
	var luck := {}
	for i in lived:
		luck[i] = _h(int(homes[i * STRIDE + 5]), 883 + int(storm.z))
	# At least two of those by the square: the storm cost them something, and that is where its crews are (street_life.gd).
	var worst := range(lived)
	worst.sort_custom(func(a: int, b: int) -> bool: return _at(homes, a, 0.0, 0.0).length_squared() < _at(homes, b, 0.0, 0.0).length_squared())
	worst = worst.slice(0, 8)
	worst.sort_custom(func(a: int, b: int) -> bool: return luck[a] < luck[b])
	worst = worst.slice(0, 2)
	for i in lived:
		if luck[i] < storm.x or i in worst:
			hurt[i] = _repaired(int(homes[i * STRIDE + 5]), storm.y)


func _repaired(k: int, season: float) -> int:
	var done := season - 1.2 * _h(k, 887)
	return 0 if done <= 0.0 else (1 if done < 1.5 else 2)

# What the people in the streets need of the plan (street_life.gd), free of the view and its models.
func for_street() -> Dictionary:
	return {"site": c, "seed": seed0, "homes": homes, "closes": closes, "lived": lived, "age": age, "front": front,
		"hurt": hurt, "streets": streets(-1.0, age), "landing": plan.get("landing", Vector3(0, 0, INF)), "to_water": plan.to_water}


# How many homes the far layer draws; the near one draws the rest.
func far_homes() -> int:
	return mini(lived, int(FAR_ROWS[level - 3]) if level >= 3 else PlacesView.residential_count(g))


# How the street a home stands on is built up: a village of single homes, a town whose first streets
# have closed into rows, with courts and arcades round the square of a large one. A row fills its plot's
# width, so neighbours make one street front; behind it and toward the edges stand single homes.
func _frontage(about: int, core: bool, r: float) -> String:
	if pop_tier < 2 or (about & 7) == Kind.BACKLAND:
		return ""
	if pop_tier == 2:
		return "row" if about & (ON_SQUARE | ON_MAIN) and r < 0.4 else ""
	if about & ON_SQUARE:
		return "arcade" if r < 0.55 else "court"
	if about & ON_MAIN:
		var closed := 0.95 if core else 0.4
		return "court" if r < 0.2 * closed else ("row" if r < closed else "")
	return "row" if core and r < 0.5 else ""


func home(i: int) -> PlacesView.Item:
	var o := i * STRIDE
	var about := int(homes[o + 4])
	var k := int(homes[o + 5])
	var kind := about & 7
	var core := homes[o + 3] < age * 0.5 or (about & ON_SQUARE) != 0
	# The heart of a place is built up first; its edges are still the huts of those who came last.
	var tier := home_tier if core or about & ON_MAIN else maxi(0, home_tier - 1)
	var key := "hut/settled"
	var s := lerpf(0.90, 1.08, _h(k, 0))
	if empty and _h(k, 53) < 0.5:
		key = "hut/worn"
	elif tier >= 1 and (tier >= 2 or k % 2 == 0):
		key = "town_house/timber" if k % 3 == 0 else "town_house/cottage"
		s = lerpf(0.85, 0.97, _h(k, 0))
	if key.begins_with("town_house/"):
		var row := _frontage(about, core, _h(k, 71))
		if int(g.get("roles", 0)) & 2 and about & BY_WATER and home_tier >= 2 and _h(k, 83) < 0.3:
			key = "town_house/storehouse"   # a port keeps its goods by the water
			s = 0.88
		elif row != "":
			key = "quarters/" + row
			s = lerpf(0.94, 1.0, _h(k, 0))
		elif k % 3 != 2 and gable:
			key = "commons/lodge"
	var hv := PlacesView.odd_home(key, pv._ctx.otherworld, biome, _h(k, 433), _h(k, 457))
	if hv == key:
		hv = PlacesView.era_home(key, era, styles, way, PlacesView._hash(pid if pid >= 0 else id, 613 + k % 3), _h(k, 601))
	if hv == key:
		hv = PlacesView.local_home(key, craft, biome, wall, short_of_timber, way, _h(k, 389), used)
	if hv == key:
		hv = PlacesView.home_variant(key, craft, tier, biome, (about & BY_WATER) != 0, _h(k, 211))
	if hv != key:
		key = hv
		var sc: Array = PlacesView.HOME_SCALE.get(key, PlacesView.ODD_HOME_SCALE.get(key, []))
		if not sc.is_empty():
			s = lerpf(sc[0], sc[1], _h(k, 0))
		elif key.begins_with("dwellings/"):
			s = minf(1.0, PlacesView.ERA_HOME_FIT_M / maxf(StructureCatalogue.extent_m(key), 1.0)) * lerpf(0.92, 1.0, _h(k, 0))
	if key == "town_house/adobe" and _h(k, 617) < 0.45:
		key = "homestead/%s_flat" % _house_plan(about, k, core)
	elif key in ["town_house/timber", "town_house/cottage", "commons/lodge"] and _h(k, 617) < 0.72:
		key = "homestead/" + _house_plan(about, k, core)
	key = pv._form(key, pid)
	if key.begins_with("homestead/"):
		s = lerpf(0.86, 0.96, _h(k, 0))
	# Its long side along the street, or its gable to it where the plot is too narrow.
	var size: Vector3 = (pv._model_bounds.get(key, AABB()) as AABB).size * s
	var turned := size.x > 11.4 and size.z < size.x
	var deep := size.x if turned else size.z
	var back := 0.0
	if kind != Kind.BACKLAND:
		back = -maxf(0.0, 0.5 * (PLOT_DEPTH - deep) - 0.8 - 2.2 * _h(k, 91) * (0.35 if home_tier >= 3 else 1.0))
	var at := _at(homes, i, 0.6 * (_h(k, 97) - 0.5), back)
	var face := homes[o + 2] + (0.0 if home_tier >= 3 else 0.16 * (_h(k, 101) - 0.5))
	if hurt.has(i):   # last, so that the same home stands on the same spot whatever state it is in
		key = SceneryAssets.in_state(key, SceneryAssets.STATES[hurt[i]])
	return PlacesView._fed(put(key, at.x, at.y, face + (PI * 0.5 if turned else 0.0), s, k, flags), id)


# How a house is laid out: end on to a town's first streets, with a byre under the same roof where the people
# farm at its edges, round a court where there is room.
func _house_plan(about: int, k: int, core: bool) -> String:
	var r := _h(k, 613)
	if (about & 7) == Kind.BACKLAND:
		return "outshot" if r < 0.6 else "ell"
	if home_tier >= 2 and (core or about & ON_MAIN):
		return "front_gable" if r < 0.48 else ("twin" if r < 0.74 else "outshot")
	if farming:
		return "byre" if r < 0.42 else ("ell" if r < 0.74 else "outshot")
	return "ell" if r < 0.4 else ("outshot" if r < 0.8 else "twin")


# --- Yards ----------------------------------------------------------------------------

# What each yard and compound is for, in the order a place comes to need them, so that a yard keeps its use.
func assign_yards(act: Dictionary) -> void:
	activity = act
	yard_uses.clear()
	compound_uses.clear()
	var lv3 := mini(level, 3)
	var barns: int = [1, 1, 2, 3][lv3]
	var herds: int = [1, 2, 3, 4][lv3] if way == 2 else 0
	if outlying >= 0:
		barns = 1 if farming else 0
		herds = 1 if way == 2 or (pop >= 90.0 and int(g.get("tamed", 0)) != 0) else 0
	if way == 2 and herds > 0:
		yard_uses.append(["pen", 0])
	if barns > 0:
		yard_uses.append(["barn", 0])
	if way != 2 and herds > 0:
		yard_uses.append(["pen", 0])
	if outlying < 0:
		var home_crafts := []
		if used & (1 << PlacesView.POTTERY):
			home_crafts.append([PlacesView.POTTERY, "workshop/kiln"])
		if used & (1 << PlacesView.WEAVING):
			home_crafts.append([PlacesView.WEAVING, "workshop/loom"])
		if not home_crafts.is_empty():
			yard_uses.append(["craft", home_crafts])
		if used & (1 << PlacesView.SMOKE_HOUSES):
			yard_uses.append(["craft", [[PlacesView.SMOKE_HOUSES, "industry/fish_smokehouse"]]])   # the lean season's food
		if used & (1 << PlacesView.GARDENS):
			yard_uses.append(["garden", 0])   # beds beside a living from water, wild land or herds
		if used & (1 << PlacesView.TENDED_WILD):
			yard_uses.append(["craft", [[PlacesView.TENDED_WILD, "farmsteads/acorn_granaries"]]])   # what the groves bear
		var goods := _goods_made(act)
		if not goods.is_empty():
			yard_uses.append(["goods", goods])
		var smiths := []
		if used & ((1 << PlacesView.COPPER) | (1 << PlacesView.BRONZE)):
			smiths.append([PlacesView.BRONZE if used & (1 << PlacesView.BRONZE) else PlacesView.COPPER, "workshop/smithy"])
		if used & (1 << PlacesView.IRON):
			smiths.append([PlacesView.IRON, "workshop/bloomery"])
		if not smiths.is_empty():
			yard_uses.append(["craft", smiths])
		_assign_works()
	for j in range(1, maxi(barns, herds)):
		if j < barns:
			yard_uses.append(["barn", j])
		if j < herds:
			yard_uses.append(["pen", j])
	yard_uses.resize(mini(yard_uses.size(), yards.size() / STRIDE))
	compound_uses.resize(mini(compound_uses.size(), compounds.size() / STRIDE))


# The goods the place makes for others this season (TownFlow), each [good, workshop, made].
func _goods_made(act: Dictionary) -> Array:
	var list := []
	var made: PackedFloat64Array = act.get("season_made", PackedFloat64Array())
	for e in [[4, "workshop/timber"], [5, "workshop/fiber"], [3, "workshop/salt"]]:
		var good: int = e[0]
		var m := float(made[good]) if good < made.size() else 0.0
		if int(act.get("specialty", -1)) == good or m > 8.0 or (int(act.get("local_shift_goods", 0)) & (1 << good)) != 0:
			list.append([good, e[1], m])
	return list


# Built From Every Age: the works a place sets up beyond its homes (PlacesView.signature_purposes), the small
# ones in yards and the large ones on ground of their own.
func _assign_works() -> void:
	var wants := PlacesView.signature_purposes(g, era)
	wants.sort_custom(func(a: Array, b: Array) -> bool: return ARRIVAL.find(a[0]) < ARRIVAL.find(b[0]))
	var landmark_ok := int(g.get("level", 2)) >= 2
	var seen := {}
	var placed := {}
	for want in wants:
		var purpose := String(want[0])
		var salt := 640 + (purpose.hash() & 0xff) + 300 * int(seen.get(purpose, 0))
		seen[purpose] = int(seen.get(purpose, 0)) + 1
		var key := StructureCatalogue.pick(purpose, era, styles, want[1], PlacesView._hash(pid if pid >= 0 else id, salt), landmark_ok,
			purpose not in ["work", "farm"], 0.0, PlacesView.signature_min_era(era, int(g.get("level", 2))))
		if key == "" or key in OF_THE_FIELDS or placed.has(key) or not SceneryAssets.has(key + "/LOD0"):
			continue
		placed[key] = true
		if StructureCatalogue.extent_m(key) <= YARD_FIT_M:
			yard_uses.append(["work", key])
		else:
			compound_uses.append(key)
	# A people that honours its ancestors raises its stones where there is room for them.
	if int(g.get("beliefs", 0)) & 2:
		compound_uses.append("faith/standing_stones")


# The models at work in the yards, for both layers.
func lay_yards() -> void:
	for j in yard_uses.size():
		var what: String = yard_uses[j][0]
		match what:
			"barn":
				_barn(j, int(yard_uses[j][1]))
			"pen":
				_pen(j, int(yard_uses[j][1]))
			"garden":
				_beds(j, int(yards[j * STRIDE + 5]))
			"craft":
				_crafts(j, yard_uses[j][1])
			"goods":
				_goods(j, yard_uses[j][1])
			"work":
				var key: String = yard_uses[j][1]
				var at := _at(yards, j, 0.0, -maxf(0.0, 0.5 * (YARD_DEPTH - _deep(key)) - 1.5))
				PlacesView._fed(put(key, at.x, at.y, yards[j * STRIDE + 2], 1.0, 5300 + j, flags), id)
	for j in compound_uses.size():
		var key: String = compound_uses[j]
		var at := _at(compounds, j, 0.0, -maxf(0.0, 0.5 * (COMPOUND_DEPTH - _deep(key)) - 2.0))
		PlacesView._fed(put(key, at.x, at.y, compounds[j * STRIDE + 2], 1.0, 5400 + j, flags), id)


func _deep(key: String) -> float:
	return (pv._model_bounds.get(key, AABB()) as AABB).size.z


func _put_in(plots: PackedFloat32Array, j: int, key: String, u: float, v: float, turn: float, s: float, salt: int, fl := 0.0) -> PlacesView.Item:
	var at := _at(plots, j, u, v)
	return put(key, at.x, at.y, plots[j * STRIDE + 2] + turn, s, salt, fl)


# Where they farm, the granary; and the raised stores kept against the lean years.
func _barn(j: int, k: int) -> void:
	var key := "granary/worn" if empty else PlacesView.odd_granary(PlacesView.local_granary(craft, biome, wall), pv._ctx.otherworld,
		biome, _h(k, 461), _h(k, 467))
	PlacesView._fed(_put_in(yards, j, key, -5.5, -5.0, 0.0, float(PlacesView.GRANARY_SCALE.get(key, 1.0)), 5000 + k, flags), id)
	if used & (1 << PlacesView.GRANARIES):
		var store := "seats/clay_store" if int(g.get("stone", 0)) & (1 << PlacesView.GRANARIES) else "seats/raised_store"
		for q in (2 if outlying < 0 else 1):
			PlacesView._styled(_put_in(yards, j, store, 4.0, -7.5 + 7.0 * q, 0.0, 1.0, 5020 + 4 * k + q),
				pv._ctx.look.practice_style(pid, PlacesView.GRANARIES))
	if not farming:
		return
	# Behind them the barn, the stacks of a good year beside it.
	if outlying < 0 and pop >= 150.0:
		_put_in(yards, j, _storm_barn(_barn_kind(), k), 2.5, 7.6, 0.0, 0.92, 5060 + k, flags)
	elif way != 2:
		_put_in(yards, j, _storm_barn("farmyard/hay_barn", k), 4.0, 7.0, 0.0, 0.9, 5060 + k)
	if not empty:
		_put_in(yards, j, "farmyard/rick_round" if _h(k, 463) < 0.6 else "farmyard/rick_long", -8.6, 6.5, PI * 0.5, 0.95, 5070 + k)
	if used & (1 << PlacesView.WHEEL) and k > 0:
		_put_in(yards, j, "farmyard/cart_shed", -5.0, -5.5, 0.0, 0.95, 5080 + k)


# Their barns are roofed as their homes are, and fare as they do.
func _storm_barn(key: String, k: int) -> String:
	var storm: Vector3 = g.get("storm_homes", Vector3.ZERO)
	if _h(k, 907 + int(storm.z)) >= storm.x:
		return key
	return SceneryAssets.in_state(key, SceneryAssets.STATES[_repaired(5060 + k, storm.y)])


# Boarded and thatched where there is timber, walled in earth where there is none.
func _barn_kind() -> String:
	return "farmyard/barn_mud" if biome in PlacesView.ARID_BIOMES or wall == PeopleLook.Wall.MUDBRICK else "farmyard/barn_great"


# A pen. Where the planet's animals are counted the pen itself is empty, whole if the place keeps any and worn if
# it does not: its beasts are alive, and out grazing by the houses (WildlifeView). Elsewhere the herd is part of the
# model: most keep the main herd (Living Resources: the kind it lives by), the rest another kind the place holds, or
# another of its land's animals of the same kind.
func _pen(j: int, k: int) -> void:
	var key := "livestock_pen/worn"
	if not empty and pv._ctx.sim.wildlife_info(0).has("total"):
		if pv._ctx.sim.wildlife_kept(id).any(func(kept: Dictionary) -> bool: return kept["bred"]):
			key = "livestock_pen/settled"
	elif not empty:
		var herd := int(g.get("herd", -2))
		var others: Array[int] = []
		for kind in [4, 5, 6]:
			if kind != herd and (int(g.get("tamed", 0)) >> kind) & 1:
				others.append(kind)
		var main := k == 0 or _h(k, 487) < 0.6
		var kind := herd
		if not main and herd >= 0 and not others.is_empty():
			kind = others[int(_h(k, 509) * others.size()) % others.size()]
		key = PlacesView.odd_pen(PlacesView.local_pen(way, biome, height_m, PlacesView._hash(id, 479) if main else _h(k, 491), kind),
			pv._ctx.otherworld, biome, _h(k, 499), _h(k, 503))
	_put_in(yards, j, key, 0.0, 1.5, 0.0, 1.0, 5100 + k)


# Capabilities You Can See: the crafts' yards. Each fire is the built material's char slot, which glows at
# night where people live. A practice's works show the style of the people it was learned from.
func _crafts(j: int, crafts: Array) -> void:
	for q in crafts.size():
		PlacesView._styled(_put_in(yards, j, String(crafts[q][1]), -5.5 + 11.0 * q, -4.0 + 5.0 * q, 0.0, 0.9, 5200 + int(crafts[q][0]),
			PlacesView.INHABITED), pv._ctx.look.practice_style(pid, int(crafts[q][0])))


func _goods(j: int, goods: Array) -> void:
	for q in mini(goods.size(), 2):
		var u := -5.5 + 11.0 * q
		PlacesView._fed(_put_in(yards, j, String(goods[q][1]), u, -3.5, 0.0, 0.88, 5240 + q, flags), id)
		if float(goods[q][2]) > 2.0:
			_put_in(yards, j, "people/worker", u + 1.5, -9.0, PI, 1.12, 5250 + q)
		if int(goods[q][0]) == 4:
			_put_in(yards, j, "cargo/timber_local", u - 1.0, 4.5, 0.3, 1.0, 5260 + q)


# --- Public ground --------------------------------------------------------------------

# What the place believes and how it decides, set up round the square where all can see it: at the bearing
# nearest the one asked for that no street, market or store stands on.
func lay_square_edge(rot: float, has_hall: bool) -> void:
	var held: Array[float] = [rot - 0.85, rot + 1.15]
	for s in (plan.streets as Array):
		var first: Vector3 = s[0]
		if Vector2(first.x, first.y).length() < 26.0:
			held.append(atan2(first.y, first.x))
	var beliefs := int(g.get("beliefs", 0))
	var shows := []
	for b in 4:
		if beliefs & (1 << b) and b != 1:
			shows.append(["shrines/" + ["river_posts", "", "feast_ground", "war_poles"][b], rot + 0.35 + 1.55 * b])
	if int(g.get("polity", 0)) == 1 and level >= 1 and level < 3:
		shows.append(["seats/council_ring", rot + PI * 0.75])
	for show in shows:
		var best: float = show[1]
		var clear := -1.0
		for step in 24:
			var a := float(show[1]) + TAU / 24.0 * float((step + 1) / 2) * (1.0 if step % 2 == 1 else -1.0)
			var least := TAU
			for b in held:
				least = minf(least, absf(angle_difference(a, b)))
			if least > clear + 0.001:
				best = a
				clear = least
			if least > 0.6:
				break
		held.append(best)
		put(String(show[0]), cos(best) * SQUARE_EDGE_M, sin(best) * SQUARE_EDGE_M, best + PI, 0.9, 5500 + held.size())
	_stalls(rot, held, has_hall)


# The pitches of a market, in an arc round the square's open side: a village on no road has none.
func _stalls(rot: float, held: Array[float], has_hall: bool) -> void:
	var trade := int(g.get("roles", 0)) & 1 != 0
	var pitches := 0
	if trade:
		pitches = [4, 5, 7, 10, 13, 16][level]
	elif home_tier >= 2:
		pitches = [0, 2, 3, 5, 7, 9][level]
	if empty:
		pitches /= 3
	var kinds: Array = ["stalls/awning", "stalls/booth", "stalls/awning", "stalls/pens"]
	if biome in PlacesView.ARID_BIOMES or biome in PlacesView.TROPICAL_BIOMES:
		kinds = ["stalls/mat", "stalls/awning", "stalls/mat", "stalls/mat"]
	elif craft == 0:
		kinds = ["stalls/mat", "stalls/mat", "stalls/booth", "stalls/pens"]
	if int(g.get("tamed", 0)) == 0:
		kinds[3] = kinds[0]
	for ring: float in ([14.5, 9.0] if not has_hall else [15.5]):
		var turns := int(TAU * ring / 5.4)
		for q in turns:
			if pitches <= 0:
				return
			var a := rot + TAU * float(q) / turns
			var clear := true
			for b in held:
				clear = clear and absf(angle_difference(a, b)) > (0.42 if ring > 12.0 else 0.75)
			if not clear or _h(q, 641 + int(ring)) < 0.25:
				continue
			pitches -= 1
			var key: String = kinds[int(_h(q, 643) * 4.0) % 4]
			PlacesView._styled(put(key, cos(a) * ring, sin(a) * ring, a + PI, 0.95, 5530 + q + int(ring) * 40), pid)


# --- The water ------------------------------------------------------------------------

# Where the first street comes down to the water: a jetty for a village, a wharf for a town, stairs of
# stone where a large one knows masonry; its boats, and its nets where it lives by them. A seaport has its
# harbour (PlacesView._harbour) instead, `served`.
func lay_waterfront(served: bool) -> void:
	if front == 0 or (front == 2 and served) or not plan.has("landing") or pop < 40.0:
		return
	var l: Vector3 = plan.landing
	if l.z > maxf(age, far_age()):
		return
	_landing(Vector2(l.x, l.y), 0, home_tier)
	# A large place has more than one way down to its boats.
	var more := clampi(home_tier - 2, 0, 3) if outlying < 0 else 0
	var last := Vector2(l.x, l.y)
	for s in (plan.streets as Array).size():
		if more <= 0:
			return
		var nodes: PackedVector3Array = plan.streets[s]
		var end := nodes[nodes.size() - 1]
		var at := Vector2(end.x, end.y)
		if end.z > age or int(plan.ranks[s]) > 1 or at.distance_to(Vector2(l.x, l.y)) < 110.0 or at.distance_to(last) < 90.0:
			continue
		if _landing(at, 1 + more, 1):
			more -= 1
			last = at


func _landing(at: Vector2, n: int, tier: int) -> bool:
	var edge: Array = pv._water_edge(self, at)
	if edge.is_empty() or (edge[0] as Vector2).distance_to(at) > (40.0 if n > 0 else 90.0):
		return false
	var bank: Vector2 = edge[0]
	var toward: Vector2 = edge[1]
	var wide: float = edge[2]
	var along := Vector2(-toward.y, toward.x)
	var face := toward.angle()
	var salt := 5700 + 40 * n
	var key := "waterfront/jetty"
	var s := clampf(wide / 34.0, 0.55, 1.0)
	if tier >= 3:
		key = "waterfront/river_stairs" if used & (1 << PlacesView.MASONRY) else "waterfront/wharf"
		s = 1.0
	elif tier == 2:
		key = "waterfront/wharf"
		s = 0.85
	_float(key, bank, face, s, salt)
	paths.append([PackedVector2Array([at, at.lerp(bank, 0.5), bank - toward * 1.5]), 1])
	var boats := clampi(1 + tier, 1, 4)
	for k in boats:
		var side := (1.0 if k % 2 == 0 else -1.0)
		var off: float = (2.6 if key == "waterfront/jetty" else 5.5 + 3.0 * (k / 2)) + 5.5 * (k / 2)
		var out_m := minf((5.0 if key == "waterfront/jetty" else 6.2) * s, wide * 0.5)
		var boat := PlacesView.odd_boat(PlacesView.harbour_boat("boats/rowing", mini(craft, 1), biome, k, _h(k + n * 8, 701), used), pv._ctx.otherworld,
			biome, _h(k + n * 8, 709), _h(k + n * 8, 719))
		var turn := face if key == "waterfront/jetty" else face + PI * 0.5
		var b := _float(boat, bank + toward * out_m + along * side * off, turn, float(PlacesView.BOAT_SCALE.get(boat, 0.95)), salt + 2 + k,
			PlacesView.BOB)
		b.lift_m = 0.1
	# The weir stands in the shallows, clear of the boats, where the place has one.
	if n == 0 and used & (1 << PlacesView.WEIRS):
		_float("industry/fish_weir", bank + toward * minf(9.0, wide * 0.5) - along * 26.0, face + PI * 0.5,
			clampf(wide / 14.0, 0.5, 1.0), salt + 20)
	var hard := bank - toward * 6.5 + along * (13.0 if tier < 2 else 17.0)
	put("waterfront/boat_hard", hard.x, hard.y, face, 0.9, salt + 10)
	if _fishes():
		for k in (1 if tier < 2 else 2):
			var racks := bank - toward * (7.0 + 5.0 * k) - along * (13.0 if tier < 2 else 17.0)
			put("waterfront/net_racks", racks.x, racks.y, face, 0.95, salt + 12 + k, PlacesView.SWAY)
		if used & (1 << PlacesView.DRYING):
			var rack := bank - toward * 13.0 + along * 14.0
			PlacesView._styled(put("works/drying_rack", rack.x, rack.y, face, 1.0, salt + 16), pv._ctx.look.practice_style(pid, PlacesView.DRYING))
	return true


# A water mill on the bank a little way along from the landing, and a windmill out past the end of a
# street (the technology web's seventh phase). The wheel or the sails turn while the mill is at work.
func lay_mills() -> Array:
	var stood := []   # where each stands, for the captures (settlement_shots.gd "at": "mill")
	var seen := int(g.get("civics", 0))
	if used & (1 << PlacesView.WATERMILL) and plan.has("landing") and (plan.landing as Vector3).z <= maxf(age, far_age()):
		var l := Vector2((plan.landing as Vector3).x, (plan.landing as Vector3).y)
		var along := plan.to_water as Vector2
		along = Vector2(-along.y, along.x).normalized()
		for off in [48.0, -55.0]:
			var edge: Array = pv._water_edge(self, l + along * off)
			if not edge.is_empty() and (edge[0] as Vector2).distance_to(l + along * off) <= 60.0:
				var bank: Vector2 = edge[0]
				var toward: Vector2 = edge[1]
				# Out past the bankside trees, its footing in the shallows and its wheel to the water.
				var at := bank + toward * 2.5
				stood.append(_float("civicworks/water_mill", at, toward.angle(), 1.0, 5900,
					PlacesView.SPIN if seen & PlacesView.SEEN_WATER_TURNS else 0).dir)
				break
	if used & (1 << PlacesView.WINDMILL):
		for end: Array in _street_ends():
			var way_out: Vector2 = end[1]
			if way_out.dot((plan.to_water as Vector2).normalized()) > 0.3:
				continue
			var at: Vector2 = end[0] + way_out * 38.0 + way_out.orthogonal() * 16.0
			stood.append(put("civicworks/windmill", at.x, at.y, way_out.angle() + PI, 1.0, 5910,
				PlacesView.SPIN if seen & PlacesView.SEEN_WIND_TURNS else 0).dir)
			break
	return stood


# Workshops, forges, furnaces, engines and the halt on a line (the technology web's eighth phase). Each
# stands only where the village has it, and shows whether it is at work. Returns where the first of each
# stands, for the captures (settlement_shots.gd "at": "works").
func lay_works() -> Dictionary:
	var seen := int(g.get("civics", 0))
	var first := {}
	var shops := (seen >> PlacesView.SEEN_SHOPS) & 3
	if outlying >= 0 or (seen >> PlacesView.SEEN_SHOPS) == 0:
		return first
	var ways := streets(-1.0, age)
	var ends := _street_ends()
	var lay := func(key: String, name: String, at: Vector2, face: float, salt: int, fl := 0) -> void:
		var it := put("manufacture/" + key, at.x, at.y, face, 1.0, salt, fl)
		if not first.has(name):
			first[name] = it.dir
	# Beside the end of a street, or wherever near it there is room, its front looking back in.
	var by_end := func(key: String, name: String, n: int, along: float, aside: float, salt: int, fl := 0) -> void:
		if ends.is_empty():
			return
		var end: Array = ends[n % ends.size()]
		var way_out: Vector2 = end[1]
		var at := _spot("manufacture/" + key, end[0] + way_out * along + way_out.orthogonal() * aside, way_out.angle(), ways)
		if at != Vector2.INF:
			lay.call(key, name, at, way_out.angle() + PI, salt, fl)
	if shops > 0:
		# One for every few thousand people, up to four: standing idle, they are all still there.
		var busy := shops == 2
		var count := clampi(1 + int(float(g.get("population", 0.0)) / 6000.0), 1, 4)
		for k in count:
			by_end.call("workshop_busy" if busy else "workshop", "workshop", k + 1, 16.0, 20.0 if k % 2 == 0 else -20.0,
				6100 + k, PlacesView.SMOKE if busy else 0)
	if seen & PlacesView.SEEN_FORGE and plan.has("landing"):
		var l := Vector2((plan.landing as Vector3).x, (plan.landing as Vector3).y)
		var along := (plan.to_water as Vector2).normalized().orthogonal()
		for off in [-92.0, 96.0, -130.0]:
			var edge: Array = pv._water_edge(self, l + along * off)
			if not edge.is_empty() and (edge[0] as Vector2).distance_to(l + along * off) <= 70.0:
				var toward: Vector2 = edge[1]
				first["forge"] = _float("manufacture/water_forge", (edge[0] as Vector2) + toward * 2.3, toward.angle(), 1.0, 6120,
					PlacesView.SPIN | PlacesView.SMOKE).dir
				break
	if seen & PlacesView.SEEN_BLAST:
		var lit := seen & PlacesView.SEEN_BLAST_LIT != 0
		by_end.call("blast_furnace_lit" if lit else "blast_furnace", "blast", 2, 44.0, -24.0, 6130, PlacesView.SMOKE if lit else 0)
	if seen & PlacesView.SEEN_ENGINE:
		var runs := seen & PlacesView.SEEN_ENGINE_RUNS != 0
		by_end.call("engine_house_run" if runs else "engine_house", "engine", 3, 34.0, 26.0, 6140,
			PlacesView.SPIN | PlacesView.SMOKE if runs else 0)
	if seen & PlacesView.SEEN_HALT:
		by_end.call("station", "station", 0, 30.0, 14.0, 6150)
		# The rails run past the platform's front, out of town both ways.
		var halt: Vector2 = Vector2.INF
		var face := 0.0
		for entry in out:
			var it: PlacesView.Item = entry[1]
			if it.key == "manufacture/station":
				halt = it.at / M
				face = ((ends[0] as Array)[1] as Vector2).angle() + PI
		if halt != Vector2.INF:
			var front := Vector2.from_angle(face) * 3.4
			var line := Vector2.from_angle(face).orthogonal()
			for k in range(-7, 8):
				var at := halt + front + line * (8.0 * k)
				put("manufacture/track", at.x, at.y, face, 1.0, 6160 + k)
	return first


# Where each street of the first two ranks now ends, and the way out of the place there: [spot, direction].
func _street_ends() -> Array:
	var ends := []
	var streets_of: Array = plan.streets
	for s in streets_of.size():
		var nodes: PackedVector3Array = streets_of[s]
		var n := nodes.size() - 1
		while n > 0 and nodes[n].z > age:
			n -= 1
		if n < 1 or int(plan.ranks[s]) > 1:
			continue
		var end := Vector2(nodes[n].x, nodes[n].y)
		ends.append([end, (end - Vector2(nodes[n - 1].x, nodes[n - 1].y)).normalized()])
	return ends


# What each way of counting, keeping and ruling sets up about the square: [the practice, the model].
const ON_THE_SQUARE := [[PlacesView.WRITTEN_LAW, "law_stone"], [PlacesView.WRITING, "scribe_house"],
	[PlacesView.SCHOOLS, "school"], [PlacesView.LENDING, "lending_house"], [PlacesView.COIN, "mint"],
	[PlacesView.WEIGHTS, "scales"], [PlacesView.SHELL_MONEY, "shell_stall"], [PlacesView.MEMORY_KEEPERS, "keepers_circle"],
	[PlacesView.KNOTS, "knot_frame"], [PlacesView.TALLIES, "tally_post"]]


# How far a model reaches from its middle, in metres.
func _reach(key: String, scale: float) -> float:
	var size: Vector3 = (pv._model_bounds.get(key, AABB()) as AABB).size * scale * pv._planet_km * 1000.0
	return 0.5 * maxf(size.x, size.z)


# Whether a piece reaching `r` metres from `at` stands on dry ground clear of the streets, the plots homes
# stand or will stand on, and what is already down.
func _free(at: Vector2, r: float, ways: Array) -> bool:
	for way in ways:
		var pts: PackedVector2Array = way[0]
		for i in range(1, pts.size()):
			if Geometry2D.get_closest_point_to_segment(at, pts[i - 1], pts[i]).distance_to(at) < r + 2.0:
				return false
	for i in lived:
		if _at(homes, i, 0.0, 0.0).distance_to(at) < r + 5.5:
			return false
	for entry in out:
		var it: PlacesView.Item = entry[1]
		if (it.at / M).distance_to(at) < r + _reach(it.key, it.scale):
			return false
	var dirs := PackedVector3Array()
	for corner: Vector2 in [Vector2.ZERO, Vector2(r, 0), Vector2(-r, 0), Vector2(0, r), Vector2(0, -r)]:
		var p := at + corner
		dirs.append(pv._offset(c, f, p.x * M, p.y * M))
	return pv._dry_points(dirs, PlacesView.DRY_MIN_M).find(0) < 0 and not pv._ctx.sim.river_covers_footprint(dirs.slice(1), 0.035)


# The free spot for `name` nearest `from`, looking outward ring by ring, or Vector2.INF.
func _spot(name: String, from: Vector2, turn: float, ways: Array) -> Vector2:
	var r := _reach(name if "/" in name else "civicworks/" + name, unit)
	for ring in 14:
		var d := ring * 4.0
		var n := 1 if ring == 0 else 12
		for k in n:
			var at := from + Vector2.from_angle(turn + TAU * k / n) * d
			if _free(at, r, ways):
				return at
	return Vector2.INF


# Everything else that shows what a place knows: water and health, power and fire, and where it counts,
# pays, teaches and remembers. A hamlet has a well and its own sick. Returns where the first of each
# stands, for the captures (settlement_shots.gd "at": "civic").
func lay_civic() -> Dictionary:
	var seen := int(g.get("civics", 0))
	var first := {}
	var ways := streets(-1.0, age)
	var ends := _street_ends()
	# Nearest first, for what should stand close in (and on the gentler ground there).
	var near_ends := ends.duplicate()
	near_ends.sort_custom(func(a: Array, b: Array) -> bool: return (a[0] as Vector2).length_squared() < (b[0] as Vector2).length_squared())
	var lay := func(name: String, at: Vector2, face: float, salt: int, fl := 0) -> void:
		var it := put("civicworks/" + name, at.x, at.y, face, 1.0, salt, fl)
		if not first.has(name):
			first[name] = it.dir
	# A piece beside one of the streets' ends, or wherever near it there is room. Its front looks back in.
	var out_of_town := func(name: String, end: Array, along: float, aside: float, salt: int, fl := 0) -> void:
		var way_out: Vector2 = end[1]
		var from: Vector2 = end[0] + way_out * along + way_out.orthogonal() * aside
		var at := _spot(name, from, way_out.angle(), ways)
		if at != Vector2.INF:
			lay.call(name, at, way_out.angle() + PI, salt, fl)

	# Wells on the verges, spread along the streets from the oldest.
	var wells := (seen >> PlacesView.SEEN_WELLS) & 7
	if outlying >= 0:
		wells = mini(wells, 1)
	var verges := []
	for way in ways:
		var pts: PackedVector2Array = way[0]
		if int(way[1]) < 2:
			for i in range(1, pts.size()):
				verges.append([pts[i - 1].lerp(pts[i], 0.5), (pts[i] - pts[i - 1]).normalized()])
	verges.sort_custom(func(a: Array, b: Array) -> bool: return (a[0] as Vector2).length_squared() < (b[0] as Vector2).length_squared())
	var dug: Array[Vector2] = []
	for v: Array in verges:
		if dug.size() >= wells:
			break
		var at: Vector2 = v[0] + (v[1] as Vector2).orthogonal() * (3.6 if dug.size() % 2 == 0 else -3.6)
		if at.length() < SQUARE_EDGE_M or dug.any(func(w: Vector2) -> bool: return w.distance_to(at) < 34.0):
			continue
		dug.append(at)
		lay.call("well", at, (v[1] as Vector2).angle(), 5920 + dug.size())

	# Stone drains down one side of the first streets.
	if seen & PlacesView.SEEN_DRAINS and outlying < 0:
		var laid := 0
		var verge := (2.3 if home_tier >= 3 else 1.6) + 0.65   # hard against the paving (PlacesView._lay_streets)
		for way in ways:
			var pts: PackedVector2Array = way[0]
			if int(way[1]) > 0:
				continue
			# One every 4 m along the street, however its points are spaced, so the line is unbroken.
			var next := 2.0
			var walked := 0.0
			for i in range(1, pts.size()):
				var long := pts[i - 1].distance_to(pts[i])
				while next <= walked + long and laid < 48:
					var d := (pts[i] - pts[i - 1]).normalized()
					var at := pts[i - 1] + d * (next - walked) + d.orthogonal() * verge
					next += 4.0
					if at.length() < SQUARE_EDGE_M:
						continue
					laid += 1
					lay.call("drain", at, d.angle(), 5930 + laid)
				walked += long

	if outlying < 0:
		_lay_health(seen, lay, out_of_town, ways, verges, near_ends)
		_lay_works(seen, lay, out_of_town, first, near_ends)
		# The square's side: each way in the order it came to matter, round from the hall's back.
		var turn := _h(0, 953) * TAU
		var slot := 0
		for piece: Array in ON_THE_SQUARE:
			if not used & (1 << int(piece[0])):
				continue
			var a := turn + TAU * 0.381966 * slot
			slot += 1
			var at := _spot(String(piece[1]), Vector2.from_angle(a) * (SQUARE_EDGE_M - 2.0), a, ways)
			if at != Vector2.INF:
				lay.call(String(piece[1]), at, (-at).angle(), 6000 + slot)
		# Stones that count the year, out in the open; the star floor toward the water.
		if used & (1 << PlacesView.CALENDAR) and not near_ends.is_empty():
			out_of_town.call("calendar_stones", near_ends[near_ends.size() - 1], 22.0, -14.0, 6020)
		if used & (1 << PlacesView.STAR_PATHS):
			var shore := (plan.to_water as Vector2).normalized()
			var from := shore * (SQUARE_EDGE_M + 24.0)
			if plan.has("landing"):
				from = Vector2((plan.landing as Vector3).x, (plan.landing as Vector3).y) - shore * 14.0 + shore.orthogonal() * 22.0
			var at := _spot("star_stones", from, 0.0, ways)
			if at != Vector2.INF:
				lay.call("star_stones", at, shore.angle(), 6021)

	# Where the sickness is, a pole with a red cloth stands at the door.
	var sick := (seen >> PlacesView.SEEN_SICK) & 3
	if sick > 0:
		var drawn := mini(lived, 200)
		var order := range(drawn)
		order.sort_custom(func(a: int, b: int) -> bool: return _h(int(homes[a * STRIDE + 5]), 947) < _h(int(homes[b * STRIDE + 5]), 947))
		for i: int in order.slice(0, ceili(drawn * [0.0, 0.1, 0.2, 0.35][sick])):
			var at := _at(homes, i, 2.6, -PLOT_DEPTH * 0.45)
			lay.call("sick_mark", at, homes[i * STRIDE + 2], 5970 + i)
	return first


func _lay_health(seen: int, lay: Callable, out_of_town: Callable, ways: Array, verges: Array, near_ends: Array) -> void:
	if seen & PlacesView.SEEN_SPRINGS:
		# By the water where there is some at hand, else back from a street near the square.
		var at := Vector2.INF
		var face := 0.0
		if plan.has("landing"):
			var l := Vector2((plan.landing as Vector3).x, (plan.landing as Vector3).y)
			var side := (plan.to_water as Vector2).orthogonal().normalized()
			var edge: Array = pv._water_edge(self, l - side * 30.0)
			if not edge.is_empty() and (edge[0] as Vector2).distance_to(l - side * 30.0) <= 60.0:
				at = (edge[0] as Vector2) - (edge[1] as Vector2) * 5.0
				face = (edge[1] as Vector2).angle()
		if at == Vector2.INF:
			var from: Vector2 = Vector2.from_angle(_h(0, 941) * TAU) * (SQUARE_EDGE_M + 8.0)
			if not verges.is_empty():
				var v: Array = verges[mini(2, verges.size() - 1)]
				from = v[0] + (v[1] as Vector2).orthogonal() * 8.0
			at = _spot("spring_house", from, 0.0, ways)
			face = (-at).angle()
		if at != Vector2.INF:
			lay.call("spring_house", at, face, 5960)
	if (seen >> PlacesView.SEEN_SICK) & 3 and seen & PlacesView.SEEN_TENDING and not near_ends.is_empty():
		out_of_town.call("sick_house", near_ends[0], 14.0, 11.0, 5980)   # a house apart
	# Shut gates: a bar across each road out.
	if seen & PlacesView.SEEN_SHUT:
		for end: Array in near_ends:
			var at: Vector2 = end[0] + (end[1] as Vector2) * 5.0
			lay.call("barrier", at, (end[1] as Vector2).angle(), 5990)


func _lay_works(seen: int, lay: Callable, out_of_town: Callable, first: Dictionary, near_ends: Array) -> void:
	# Kilns, and in a large town a furnace, out past the streets' ends where their smoke troubles nobody.
	if seen & PlacesView.SEEN_FURNACE:
		var lit := (seen & PlacesView.SEEN_FURNACE_LIT) != 0
		var smoke := PlacesView.SMOKE if lit else 0
		var kilns := clampi(level - 2, 1, 3)
		var k := 0
		for end: Array in near_ends:
			if k >= kilns:
				break
			var furnace := level >= 3 and k == 0
			var name := ("furnace" if furnace else "kiln") + ("_lit" if lit else "")
			out_of_town.call(name, end, 14.0, -10.0, 5940 + k, smoke)
			k += 1

	if used & (1 << PlacesView.PUMPS) and not near_ends.is_empty():
		out_of_town.call("pump", near_ends[mini(1, near_ends.size() - 1)], 20.0, 14.0, 6030,
			PlacesView.SPIN if seen & PlacesView.SEEN_PUMP_TURNS else 0)

	# Water raised to the fields: a wheel in the stream where there is one, else a sweep.
	if used & (1 << PlacesView.WATER_LIFT):
		var turning := PlacesView.SPIN if seen & PlacesView.SEEN_LIFT_TURNS else 0
		if plan.has("landing"):
			var l := Vector2((plan.landing as Vector3).x, (plan.landing as Vector3).y)
			var along := (plan.to_water as Vector2).orthogonal().normalized()
			for off: float in [-40.0, 80.0, -90.0, 110.0]:
				var edge: Array = pv._water_edge(self, l + along * off)
				if edge.is_empty() or (edge[0] as Vector2).distance_to(l + along * off) > 60.0:
					continue
				var bank: Vector2 = edge[0]
				var toward: Vector2 = edge[1]
				if front == 1:   # a river turns a wheel of pots; a still shore cannot
					first["lifting_wheel"] = _float("civicworks/lifting_wheel", bank + toward * 2.0, toward.angle(), 1.0, 6040, turning).dir
				else:
					lay.call("sweep", bank - toward * 1.5, toward.angle(), 6041)
				return
		if not near_ends.is_empty():
			out_of_town.call("sweep", near_ends[near_ends.size() - 1], 10.0, 12.0, 6042)


func _fishes() -> bool:
	for held in ["season_made", "stock"]:
		var goods: PackedFloat64Array = activity.get(held, PackedFloat64Array())
		if goods.size() > 2 and goods[2] > 1.0:
			return true
	return false


func _float(key: String, at: Vector2, face: float, s: float, salt: int, fl := 0.0) -> PlacesView.Item:
	var it := put(key, at.x, at.y, face, s, salt, fl)
	afloat.append(out.pop_back())
	return it


# --- Streets --------------------------------------------------------------------------

# The streets laid by `to`, from where a layer that reached `from` left off, each [its points in metres, its
# rank]. They bend between the plan's nodes.
func streets(from: float, to: float) -> Array:
	var list := []
	var all: Array = plan.streets
	var ranks: PackedInt32Array = plan.ranks
	for s in all.size():
		var nodes: PackedVector3Array = all[s]
		if nodes[0].z > to or nodes[nodes.size() - 1].z <= from:
			continue
		var pts := PackedVector2Array()
		var first := 0
		while first + 1 < nodes.size() and nodes[first + 1].z <= from:
			first += 1
		if first == 0 and Vector2(nodes[0].x, nodes[0].y).length() < 26.0:
			pts.append(Vector2(nodes[0].x, nodes[0].y) * 0.5)   # out of the square
		for n in range(first, nodes.size()):
			if nodes[n].z > to and n > 0:
				break
			var p := Vector2(nodes[n].x, nodes[n].y)
			if not pts.is_empty() and n >= 1 and n + 1 < nodes.size():
				var before := pts[pts.size() - 1]
				var prev := Vector2(nodes[maxi(n - 2, 0)].x, nodes[maxi(n - 2, 0)].y)
				var next := Vector2(nodes[n + 1].x, nodes[n + 1].y)
				if before.distance_to(p) > 8.0:
					pts.append((9.0 * (before + p) - prev - next) / 16.0 if n >= 2 else (before + p) * 0.5)
			pts.append(p)
		if pts.size() >= 2:
			list.append([pts, ranks[s]])
	return list


# How far out the far layer's streets go: past its homes, its yards at work and the way down to the water.
func far_age() -> float:
	var n := far_homes()
	var reach := homes[(n - 1) * STRIDE + 3] + 8.0 if n > 0 else 20.0
	for j in yard_uses.size():
		reach = maxf(reach, yards[j * STRIDE + 3] + 6.0)
	for j in compound_uses.size():
		reach = maxf(reach, compounds[j * STRIDE + 3] + 30.0)
	if plan.has("landing") and pop >= 60.0:
		reach = maxf(reach, minf((plan.landing as Vector3).z + 1.0, reach + 90.0))
	return reach


# --- The near layer -------------------------------------------------------------------

# Everything the far layer leaves out. `drawn` homes are already standing.
func lay_near(drawn: int) -> void:
	near = true
	for i in range(drawn, lived):
		home(i)
	var plants: Array = SceneryView.PLANTS.get(biome, [])
	var green := clampf(float(plants[0]) if not plants.is_empty() else 0.0, 0.0, 1.2)
	for i in lived:
		_garden(i, plants, green)
	for j in closes.size() / STRIDE:
		_close(j, plants, green)
	_terraces()
	# The plots of those who have gone.
	var material: String = PlacesView.RUIN_MATERIALS[clampi([1, 0, 2, 3][clampi(wall, 0, 3)], 0, 3)]
	for i in range(lived, homes.size() / STRIDE):
		var k := int(homes[i * STRIDE + 5])
		if int(homes[i * STRIDE + 4]) & 7 == Kind.INFILL or _h(k, 131) < 0.4:
			continue
		var stage: String = PlacesView.RUIN_STAGES[1 if _h(k, 137) < 0.6 else 2]
		PlacesView._styled(_put_in(homes, i, "ruins/%s_%s" % [material, stage], 0.0, 0.0, 0.0, lerpf(0.9, 1.05, _h(k, 0)), k,
			float(PlacesView.RUIN) + 0.9 * _h(k, 139)), pid)
	_spare_yards(plants)
	_spare_compounds(plants)
	_teams()
	if outlying >= 0:
		_green(plants)


# What bounds a plot here: earth where they build in it, field stone where wood is short, and otherwise what
# the people have always used, hurdles, rails or a laid hedge.
func _bound() -> String:
	if biome in PlacesView.ARID_BIOMES or wall == PeopleLook.Wall.MUDBRICK:
		return "closes/mud_wall" if home_tier >= 1 else "closes/wattle"
	if short_of_timber or wall == PeopleLook.Wall.STONE:
		return "closes/drystone"
	if biome in PlacesView.TROPICAL_BIOMES or biome in PlacesView.COLD_BIOMES:
		return "closes/wattle" if biome in PlacesView.TROPICAL_BIOMES else "closes/rails"
	return ["closes/hedge", "closes/wattle", "closes/rails"][int(PlacesView._hash(pid if pid >= 0 else id, 733) * 3.0) % 3]


# Fences round a plot of half width `hw` and half depth `hd`: its back, its sides and, with `front_too`, its
# street side either side of a gate.
func _fence(plots: PackedFloat32Array, j: int, hw: float, hd: float, front_too: bool) -> void:
	var kind := _bound()
	var line := func(u0: float, v0: float, u1: float, v1: float) -> void:
		var a := _at(plots, j, u0, v0)
		var b := _at(plots, j, u1, v1)
		var n := maxi(1, roundi(a.distance_to(b) / RUN))
		for q in n:
			runs.append([kind, a.lerp(b, float(q) / n), a.lerp(b, float(q + 1) / n), RUN])
	line.call(-hw, hd, hw, hd)
	line.call(-hw, -hd, -hw, hd)
	line.call(hw, -hd, hw, hd)
	if front_too:
		line.call(-hw, -hd, -1.6, -hd)
		line.call(1.6, -hd, hw, -hd)
		runs.append(["closes/gate", _at(plots, j, -1.6, -hd), _at(plots, j, 1.6, -hd), 3.2])


# Ground kept for a later house: a kitchen garden, fruit trees, a paddock or the year's stacks until then.
func _close(j: int, plants: Array, green: float) -> void:
	var k := int(closes[j * STRIDE + 5])
	var r := _h(k, 331)
	var worked := true
	if farming and r < 0.46:
		_put_in(closes, j, "closes/beds", -1.5, -2.9, 0.0, 1.0, 40000 + 4 * k)
		if r < 0.3:
			_put_in(closes, j, "closes/beans" if r < 0.2 else "closes/beds", 1.3, 2.9, 0.0, 1.0, 40001 + 4 * k)
	elif farming and r < 0.64:
		for q in 5:
			_tree(plants, _at(closes, j, -3.2 + 3.2 * (q % 3) + (1.6 if q > 2 else 0.0), -3.0 + 6.0 * (q / 3)), 41000 + k * 8 + q, 0.34, 0.46)
	elif int(g.get("tamed", 0)) != 0 and r < 0.78:
		_put_in(closes, j, "farmyard/trough", 2.5, 3.5, 0.0, 1.0, 40000 + 4 * k)
	elif r < 0.88 and not empty:
		_put_in(closes, j, "farmyard/rick_long" if farming and r < 0.83 else "farmyard/woodpile", -1.5, 2.0, 0.0, 0.9, 40000 + 4 * k)
	else:
		worked = false
		if _h(k, 347) < 0.3 + 0.5 * green:
			_tree(plants, _at(closes, j, 4.0 * (_h(k, 349) - 0.5), 5.0 * (_h(k, 353) - 0.5)), 41000 + k * 8, 0.6, 0.9)
	if _h(k, 337) < (0.72 if worked else 0.12):
		_fence(closes, j, 5.4, 6.4, int(closes[j * STRIDE + 4]) & 7 == Kind.INFILL)


# Where a plot stands above its street, its front is walled up and steps climb to the door.
const TERRACE_RISE_M := 1.9
func _terraces() -> void:
	if home_tier < 1:
		return
	var dirs := PackedVector3Array()
	for i in lived:
		for v: float in [-0.5 * PLOT_DEPTH, 0.5 * PLOT_DEPTH]:
			var p := _at(homes, i, 0.0, v)
			dirs.append(pv._offset(c, f, p.x * M, p.y * M))
	var known: Array = pv._ctx.known
	var radii: PackedFloat64Array = pv._ctx.sim.land_samples(known[0], known[1], dirs, pv._ctx.exag)[2]
	if radii.size() != dirs.size():
		return
	for i in lived:
		if int(homes[i * STRIDE + 4]) & 7 == Kind.BACKLAND or (radii[2 * i + 1] - radii[2 * i]) * pv._planet_km * 1000.0 < TERRACE_RISE_M:
			continue
		runs.append(["closes/retaining", _at(homes, i, -5.6, -6.7), _at(homes, i, -1.1, -6.7), RUN])
		runs.append(["closes/retaining", _at(homes, i, 1.1, -6.7), _at(homes, i, 5.6, -6.7), RUN])
		runs.append(["closes/steps", _at(homes, i, -1.0, -6.7), _at(homes, i, 1.0, -6.7), 2.0])


# A home's own ground: a wall or a fence between it and the next along the street, its garden closed in
# behind, its wood, its bees, a tree.
func _garden(i: int, plants: Array, green: float) -> void:
	var o := i * STRIDE
	var k := int(homes[o + 5])
	var about := int(homes[o + 4])
	var dense := home_tier >= 3 and homes[o + 3] < age * 0.5
	if (about & 7) == Kind.BACKLAND:
		_back_court(i, k, plants, green)
		return
	if home_tier >= 1:
		var kind := _bound()
		var next := _neighbour(i)
		if next >= 0 and _h(k, 409) < (0.85 if dense or about & ON_MAIN else 0.6):
			runs.append([kind, _at(homes, i, 3.0, -5.0), _at(homes, next, -3.0, -5.0), RUN])
		if _h(k, 421) < (0.2 if dense else 0.42):
			runs.append([kind, _at(homes, i, 5.5, -5.0), _at(homes, i, 5.5, 0.7), RUN])
			runs.append([kind, _at(homes, i, 5.5, 0.7), _at(homes, i, 5.5, 6.4), RUN])
			runs.append([kind, _at(homes, i, 5.5, 6.4), _at(homes, i, 0.0, 6.4), RUN])
			runs.append([kind, _at(homes, i, 0.0, 6.4), _at(homes, i, -5.5, 6.4), RUN])
			if next < 0:
				runs.append([kind, _at(homes, i, 3.0, -5.0), _at(homes, i, 5.5, -5.0), RUN])
		if farming and not dense and _h(k, 431) < 0.34:
			_put_in(homes, i, "closes/beds" if _h(k, 433) < 0.7 else "closes/beans", 0.8, 4.4, 0.0, 0.72, 43000 + k)
			return
	if _h(k, 157) < 0.3 and not (biome in PlacesView.ARID_BIOMES):
		_put_in(homes, i, "farmyard/woodpile", 5.0 * (1.0 if _h(k, 163) < 0.5 else -1.0), 2.0, PI * 0.5, 0.9, 9000 + k)
	elif farming and not dense and _h(k, 151) < 0.12:
		_put_in(homes, i, "farmyard/hives", 2.5, 5.4, PI, 0.95, 9000 + k)
	if _h(k, 167) < (0.06 if dense else 0.12) + 0.2 * green:
		_tree(plants, _at(homes, i, 8.0 * (_h(k, 173) - 0.5), 5.6), k, 0.5, 0.8)


# Behind the streets' houses people keep what room is left: a bed of greens, a fruit tree, wood under a wall.
func _back_court(i: int, k: int, plants: Array, green: float) -> void:
	var side := 1.0 if _h(k, 163) < 0.5 else -1.0
	var r := _h(k, 439)
	if farming and r < 0.34:
		_put_in(homes, i, "closes/beds" if _h(k, 433) < 0.75 else "closes/beans", 0.6 * side, 5.0, 0.0, 0.62, 43000 + k)
	elif r < 0.5 and not (biome in PlacesView.ARID_BIOMES):
		_put_in(homes, i, "farmyard/woodpile", 4.8 * side, 1.5, PI * 0.5, 0.85, 9000 + k)
	elif _h(k, 167) < 0.12 + 0.4 * green:
		_tree(plants, _at(homes, i, 4.4 * side, 5.2), k, 0.42, 0.7)
	if _h(k, 421) < 0.34:
		var kind := _bound()
		runs.append([kind, _at(homes, i, 5.5 * side, -4.0), _at(homes, i, 5.5 * side, 1.2), RUN])
		runs.append([kind, _at(homes, i, 5.5 * side, 1.2), _at(homes, i, 5.5 * side, 6.4), RUN])
		runs.append([kind, _at(homes, i, 5.5 * side, 6.4), _at(homes, i, 0.0, 6.4), RUN])


# The home on the next plot along the same side of the street, or -1.
func _neighbour(i: int) -> int:
	if _plot_at.is_empty():
		for j in lived:
			if int(homes[j * STRIDE + 4]) & 7 != Kind.BACKLAND:
				_plot_at[Vector2i((_at(homes, j, 0.0, 0.0) / 6.0).floor())] = j
	var at := _at(homes, i, PLOT_WIDTH, 0.0)
	var c0 := Vector2i((at / 6.0).floor())
	for q in 9:
		var j: int = _plot_at.get(c0 + Vector2i(q % 3 - 1, q / 3 - 1), -1)
		if j >= 0 and j != i and _at(homes, j, 0.0, 0.0).distance_to(at) < 3.5 \
				and absf(angle_difference(homes[i * STRIDE + 2], homes[j * STRIDE + 2])) < 0.4:
			return j
	return -1


func _tree(plants: Array, at: Vector2, k: int, low: float, high: float) -> void:
	if plants.is_empty():
		return
	var species: Array = plants[1][0]
	var pick := _h(k, 887)
	for option in plants[1]:
		pick -= float(option[2])
		if pick <= 0.0:
			species = option
			break
	put("%s/%s" % [species[0], species[1]], at.x, at.y, TAU * _h(k, 881), lerpf(low, high, _h(k, 947)), 11000 + k, PlacesView.SWAY)


# Yards no one trade has: ricks and wood, a kitchen garden, an orchard, a few beasts where they keep them.
func _spare_yards(plants: Array) -> void:
	for j in range(yard_uses.size(), yards.size() / STRIDE):
		if yards[j * STRIDE + 3] > age:
			break
		var k := int(yards[j * STRIDE + 5])
		var r := _h(k, 191)
		if r < 0.22 and int(g.get("tamed", 0)) != 0 and not empty:
			_pen(j, 8 + k)
		elif r < 0.62 and farming:
			_beds(j, k)
		else:
			for q in 6:
				_tree(plants, _at(yards, j, -7.5 + 7.5 * (q % 3) + 1.5 * (_h(k, 200 + q) - 0.5), -5.0 + 9.0 * (q / 3)), 17000 + k * 8 + q, 0.45, 0.62)


# Kitchen beds and a garden patch, fenced.
func _beds(j: int, k: int) -> void:
	for q in 6:
		_put_in(yards, j, "commons/garden" if _h(k, 193 + q) < 0.2 else ("closes/beans" if _h(k, 193 + q) < 0.45 else "closes/beds"),
			-7.6 + 7.6 * (q % 3), -5.6 + 10.0 * (q / 3), 0.0, 1.05, 13000 + k * 8 + q)
	_fence(yards, j, 12.0, 11.5, true)


func _spare_compounds(plants: Array) -> void:
	for j in range(compound_uses.size(), compounds.size() / STRIDE):
		if compounds[j * STRIDE + 3] > age:
			break
		var k := int(compounds[j * STRIDE + 5])
		for q in 20:
			if _h(k, 220 + q) < 0.85:
				_tree(plants, _at(compounds, j, -16.0 + 8.0 * (q % 5) + 1.2 * (_h(k, 260 + q) - 0.5), -12.0 + 8.0 * (q / 5)), 23000 + k * 24 + q, 0.42, 0.58)
		_fence(compounds, j, 21.0, 18.0, true)


# The teams at work in the fields the streets run out to, where they know the plough.
func _teams() -> void:
	if not farming or not used & (1 << PlacesView.PLOUGH) or empty:
		return
	var left := 1 if outlying >= 0 else 2 + home_tier
	for s in (plan.streets as Array).size():
		var nodes: PackedVector3Array = plan.streets[s]
		if left <= 0:
			return
		if int(plan.ranks[s]) > 1 or nodes.size() < 3 or nodes[1].z > age or _h(s, 821) < 0.4:
			continue
		var n := nodes.size() - 1
		while n > 1 and nodes[n].z > age:
			n -= 1
		var way_out := (Vector2(nodes[n].x, nodes[n].y) - Vector2(nodes[n - 1].x, nodes[n - 1].y)).normalized()
		var at := Vector2(nodes[n].x, nodes[n].y) + way_out * lerpf(45.0, 80.0, _h(s, 823)) + way_out.orthogonal() * lerpf(-25.0, 25.0, _h(s, 827))
		PlacesView._styled(put("works/plough_team", at.x, at.y, way_out.angle() + PI * 0.5, 1.0, 5800 + s), pv._ctx.look.practice_style(pid, PlacesView.PLOUGH))
		left -= 1


# A hamlet's own green: its well and a tree.
func _green(plants: Array) -> void:
	put("town_props/well", 3.0 * (_h(0, 301) - 0.5), 4.0, 0.0, 1.1, 5600)
	_tree(plants, Vector2(-9.0, 5.0 * (_h(0, 307) - 0.5)), 29000, 0.95, 1.15)


# --- Walls ----------------------------------------------------------------------------

# The wall round the homes that stood when it was last raised, with an opening wherever a street runs out.
func lay_wall() -> void:
	if not used & (1 << PlacesView.PALISADES) or outlying >= 0 or lived < 6:
		return
	var inside := lived
	for n: int in WALL_HOMES:
		if n <= lived:
			inside = n
	var pts := PackedVector2Array()
	for i in inside:
		pts.append(_at(homes, i, 0.0, 0.0))
	var reach := homes[(inside - 1) * STRIDE + 3]
	for j in yards.size() / STRIDE:
		if yards[j * STRIDE + 3] <= reach:
			for v in [-10.0, 10.0]:
				pts.append(_at(yards, j, 0.0, v))
	var rings := Geometry2D.offset_polygon(Geometry2D.convex_hull(pts), WALL_OFF_M, Geometry2D.JOIN_ROUND)
	if rings.is_empty():
		return
	var ring: PackedVector2Array = rings[0]
	var kind := "defences/palisade"
	var stone := int(g.get("stone", 0)) & (1 << PlacesView.PALISADES) != 0
	if stone:
		kind = "defences/earth_wall" if wall == PeopleLook.Wall.MUDBRICK and SceneryAssets.has("defences/earth_wall/LOD0") else "defences/stone_wall"
	var who: int = pv._ctx.look.practice_style(pid, PlacesView.PALISADES)
	var ways := streets(-1.0, age + 40.0)
	var gates := 0
	var middle := Vector2.ZERO
	for p in ring:
		middle += p / ring.size()
	var length := 0.0
	for i in ring.size():
		length += ring[i].distance_to(ring[(i + 1) % ring.size()])
	var n := ceili(length / PlacesView.RUN_M)
	var stretch := length / (float(n) * PlacesView.RUN_M)
	var step := length / n
	var i := 0
	var along := 0.0
	for q in n:
		var want := (float(q) + 0.5) * step
		var span := ring[i].distance_to(ring[(i + 1) % ring.size()])
		while along + span < want and i < ring.size() - 1:
			along += span
			i += 1
			span = ring[i].distance_to(ring[(i + 1) % ring.size()])
		var way_on := (ring[(i + 1) % ring.size()] - ring[i]).normalized()
		var p := ring[i] + way_on * (want - along)
		var outward := Vector2(way_on.y, -way_on.x)
		if outward.dot(p - middle) < 0.0:
			outward = -outward
		var a := p - way_on * 0.62 * step
		var b := p + way_on * 0.62 * step
		var crossed := -1
		for w in ways:
			var line: PackedVector2Array = w[0]
			for s in line.size() - 1:
				if Geometry2D.segment_intersects_segment(line[s], line[s + 1], a, b) != null:
					crossed = int(w[1]) if crossed < 0 else mini(crossed, int(w[1]))
					break
		var key := kind
		if crossed >= 0:
			if crossed > 1 or kind != "defences/palisade":
				continue
			key = "defences/palisade_gate"
			gates += 1
		PlacesView._styled(put(key, p.x, p.y, atan2(outward.y, outward.x), stretch, 6000 + q), who)
	if stone and used & (1 << PlacesView.IRON) and level >= 3:
		var at := middle + (ring[0] - middle) * 0.94
		PlacesView._styled(put("forts/watchtower", at.x, at.y, 0.0, 1.0, 6900), who)
