# Peoples You Can Tell Apart: how a people looks, from the core's look model
# (sim/core look.h, in the snapshot as society.peoples[].look) to the colours and
# forms the places draw. Nothing here is decided by the view: the core says
# which wall, roofing, wash, hue and roof form a people has; this file only
# gives those names their pigments and keeps two small textures the scenery
# shader reads, so a change of look recolours the models without laying a
# village out again.
#
# look layout (PackedFloat32Array, integers stored as floats):
#   0 roof  1 roof_from  2 wall  3 roofing  4 wash  5 hue  6 trim_light
#   7 accent_hue  8 accent_from  9 drift  10..14 practice_from[0..4]  15 faith
#   16.. practice_from[5..] (the later capabilities)
# No `look` (an older core, or a people the core has not described): the
# people gets no colour row (alpha 0, the shader leaves the models in their
# biome's palette, as before) and the gable roof form.
#
# Trait -> colour (sRGB). Change a pigment here and nothing else:
#   wall colour   wall material (WALL_BASE: daub ochre-tan, timber weathered
#                 brown, mudbrick red-tan, stone grey) x the wash (0 dark
#                 .. 1 lime-white): lightness factor lerp(0.55, 1.15, wash),
#                 then toward chalk over wash 0.6..1.
#   roof colour   roofing (ROOF_BASE: thatch straw, shingle dark grey-brown,
#                 turf green-brown, earth ochre-brown, fired tile terracotta
#                 where its villages have kilns and masons) x a modest lineage
#                 shift from hue (warm/cool +-6%, lightness 0.92..1.08).
#   trim colour   hue (turns) read along PIGMENTS (madder, ochre, saffron,
#                 verdigris, woad teal, woad blue, plum, rose: earthy
#                 pigments, not neon) x trim_light: factor lerp(0.28, 1.6, tl),
#                 sooty toward black below 0.2, chalky above 0.7, so greyscale
#                 still separates two peoples of one hue.
#   accent colour accent_hue along PIGMENTS at a fixed mid lightness (1.05).
#   lender trims  for each practice p: the trim colour of look.practice_from[p]
#                 (the people whose style its works show), else the people's
#                 own trim.
#
# Textures (both updated only when their inputs change, on the main thread):
#   village_people  FOOD_W x FOOD_W, RG8: a texel per group id, R + 256 G =
#                   people id + 1 (0: none), so ids up to 65534 work.
#   people_look     PEOPLE_W x (PEOPLE_BANDS * ROWS), RGBA8: people id p is at
#                   x = p % PEOPLE_W, band (p / PEOPLE_W) % PEOPLE_BANDS (ids
#                   past PEOPLE_W * PEOPLE_BANDS wrap); the band's ROWS rows
#                   are wall, roof, trim, accent, lender trim 0..4, field style
#                   (ROW_STYLE). Alpha 1 where the people has a look, 0 where
#                   it has none. The ground shader (region_body.gdshaderinc)
#                   reads wall, roof and field style from it by the people
#                   ids of texture H, so a town and its farmland show the people.
#
# Field style (pattern, not heading), by the people's farming villages (way
# farming), weighted by population: if the villages using canals (practice 1)
# hold at least half of the farming population and at least as much as those
# using the plough (practice 2): a regular grid; else if the plough villages
# hold at least half: long parallel strips; otherwise irregular plots.
class_name PeopleLook
extends RefCounted

const FOOD_W := 256                  # the same size as places_view's village_food
const PEOPLE_W := 256
const PEOPLE_BANDS := 4
const ROWS := 10
const ROW_WALL := 0
const ROW_ROOF := 1
const ROW_TRIM := 2
const ROW_ACCENT := 3
const ROW_LENDER := 4                # five rows, one a practice
const ROW_STYLE := 9                 # R 1: its farmland is strips (the plough); G 1: a grid (the canals); both 0: irregular plots
const PRACTICES := 5
const LOOK_FIELDS := 16

const FIELDS_IRREGULAR := 0
const FIELDS_STRIPS := 1
const FIELDS_GRID := 2

enum Roof { GABLE, STEEP, FLAT, ROUND }
enum Wall { DAUB, TIMBER, MUDBRICK, STONE }
enum Roofing { THATCH, SHINGLE, TURF, EARTH, TILE }

const WALL_BASE := [Color(0.80, 0.68, 0.50), Color(0.52, 0.38, 0.26), Color(0.76, 0.54, 0.38), Color(0.64, 0.63, 0.60)]
const ROOF_BASE := [Color(0.74, 0.60, 0.34), Color(0.31, 0.27, 0.24), Color(0.36, 0.41, 0.23), Color(0.63, 0.43, 0.27),
	Color(0.66, 0.30, 0.20)]
const CHALK := Color(0.94, 0.92, 0.85)
const SOOT := Color(0.11, 0.09, 0.08)
# Hue (turns) -> pigment, looping: madder, ochre, saffron, verdigris, woad teal, woad blue, plum, rose.
const PIGMENTS := [
	[0.00, Color(0.68, 0.17, 0.14)],
	[0.10, Color(0.78, 0.46, 0.13)],
	[0.18, Color(0.84, 0.68, 0.18)],
	[0.36, Color(0.27, 0.52, 0.30)],
	[0.52, Color(0.17, 0.46, 0.56)],
	[0.64, Color(0.19, 0.29, 0.62)],
	[0.78, Color(0.45, 0.24, 0.50)],
	[0.90, Color(0.72, 0.24, 0.38)],
	[1.00, Color(0.68, 0.17, 0.14)],
]

var village_people: ImageTexture
var people_look: ImageTexture
var _vp_img: Image
var _pl_img: Image
var _group_sig := PackedInt32Array()
var _look_sig := PackedFloat32Array()
var _scratch_groups := PackedInt32Array()
var _scratch_looks := PackedFloat32Array()
var serial := 0                      # counts changes of the looks (for the far clusters' texture)
var _cluster_arrays := []
var _cluster_arrays_serial := -1
var _by_id := {}                    # people id -> {roof, wall, roofing, practice_from, faith, wall_c, roof_c, trim_c, accent_c}
var _pattern := {}                   # people id -> FIELDS_*
var _style := {}                     # people id -> roof form * 8 + wall material (the layout's key)


func _init(textures := true) -> void:
	if not textures:
		return
	_vp_img = Image.create(FOOD_W, FOOD_W, false, Image.FORMAT_RG8)
	village_people = ImageTexture.create_from_image(_vp_img)
	_pl_img = Image.create(PEOPLE_W, PEOPLE_BANDS * ROWS, false, Image.FORMAT_RGBA8)
	people_look = ImageTexture.create_from_image(_pl_img)


# Called with every snapshot (cheap when nothing changed).
func sync(state: Dictionary, sim = null) -> void:
	var so: Dictionary = state.get("society", {})
	var peoples: Array = so.get("peoples", [])
	var changed := _sync_looks(peoples)
	if so.has("groups"):
		if _sync_patterns(so["groups"]):
			changed = true
	else:
		if _sync_patterns_from_peoples(peoples):
			changed = true
	if changed:
		_write_looks()
	if sim != null:
		sim.sync_village_people_texture(village_people)
	else:
		_sync_groups(so.get("groups", []))


func clear() -> void:
	_group_sig = PackedInt32Array()
	_look_sig = PackedFloat32Array()
	_cluster_arrays = []
	_cluster_arrays_serial = -1
	_by_id.clear()
	_style.clear()
	_pattern.clear()


# Layout jobs only need the immutable style entries. The next sync replaces
# entries in the live index, never edits an existing entry.
func layout_copy() -> PeopleLook:
	var copy := PeopleLook.new(false)
	copy._by_id = _by_id.duplicate()
	return copy


func cluster_colour_arrays() -> Array:
	if _cluster_arrays_serial == serial and not _cluster_arrays.is_empty():
		return _cluster_arrays
	_cluster_arrays_serial = serial
	var n := _by_id.size()
	var ids := PackedInt32Array()
	var walls := PackedColorArray()
	var roofs := PackedColorArray()
	ids.resize(n)
	walls.resize(n)
	roofs.resize(n)
	var idx := 0
	for id in _by_id:
		var e: Dictionary = _by_id[id]
		ids[idx] = int(id)
		walls[idx] = e["wall_c"]
		roofs[idx] = e["roof_c"]
		idx += 1
	_cluster_arrays = [ids, walls, roofs]
	return _cluster_arrays


func _sync_patterns_from_peoples(peoples: Array) -> bool:
	var next := {}
	for p in peoples:
		var pat := int(p.get("field_pattern", -1))
		if pat >= 0:
			next[int(p["id"])] = pat
	if next == _pattern:
		return false
	_pattern = next
	return true


# Parses the looks if they changed; true when they did (the image is written by _write_looks).
func _sync_looks(peoples: Array) -> bool:
	_scratch_looks.resize(0)
	for p in peoples:
		_scratch_looks.append(float(int(p["id"])))
		var look: PackedFloat32Array = p.get("look", PackedFloat32Array())
		if look.size() >= LOOK_FIELDS:
			_scratch_looks.append_array(look)
		else:
			_scratch_looks.append(-1.0)
	if _scratch_looks == _look_sig:
		return false
	_look_sig = _scratch_looks.duplicate()
	_by_id.clear()
	_style.clear()
	for p in peoples:
		var look: PackedFloat32Array = p.get("look", PackedFloat32Array())
		if look.size() < LOOK_FIELDS:
			continue
		var id := int(p["id"])
		# practice_from: the first five practices at 10..14, the later capabilities at 16.. (Capabilities You Can See).
		var pf := PackedInt32Array([int(look[10]), int(look[11]), int(look[12]), int(look[13]), int(look[14])])
		for q in range(16, look.size()):
			pf.append(int(look[q]))
		var e := {"roof": int(look[0]), "roof_from": int(look[1]), "wall": int(look[2]), "roofing": int(look[3]),
			"faith": int(look[15]), "practice_from": pf,
			"wall_c": wall_colour(int(look[2]), look[4]), "roof_c": roof_colour(int(look[3]), look[5]),
			"trim_c": trim_colour(look[5], look[6]), "accent_c": pigment(look[7], 1.05)}
		_by_id[id] = e
		_style[id] = clampi(int(e["roof"]), 0, 3) * 8 + clampi(int(e["wall"]), 0, 3)
	return true


# The field style of each people from its farming villages (see the top); true when one changed.
func _sync_patterns(groups: Array) -> bool:
	var farm := {}                       # people -> [farming population, plough, canals]
	for g in groups:
		if int(g.get("way", 0)) != 1:
			continue
		var pid := int(g.get("people", -1))
		if pid < 0:
			continue
		var e: Array = farm.get(pid, [0.0, 0.0, 0.0])
		var pop := float(g.get("population", 0.0))
		var used := int(g.get("practices", 0))
		e[0] += pop
		if used & 4:
			e[1] += pop
		if used & 2:
			e[2] += pop
		farm[pid] = e
	var next := {}
	for pid in farm:
		var e: Array = farm[pid]
		var all: float = maxf(e[0], 1e-6)
		next[pid] = FIELDS_GRID if (e[2] >= 0.5 * all and e[2] >= e[1]) else (FIELDS_STRIPS if e[1] >= 0.5 * all else FIELDS_IRREGULAR)
	if next == _pattern:
		return false
	_pattern = next
	return true


func _write_looks() -> void:
	_pl_img.fill(Color(0, 0, 0, 0))
	for id in _by_id:
		var e: Dictionary = _by_id[id]
		var x: int = int(id) % PEOPLE_W
		var y: int = ((int(id) / PEOPLE_W) % PEOPLE_BANDS) * ROWS
		_pl_img.set_pixel(x, y + ROW_WALL, _opaque(e["wall_c"]))
		_pl_img.set_pixel(x, y + ROW_ROOF, _opaque(e["roof_c"]))
		_pl_img.set_pixel(x, y + ROW_TRIM, _opaque(e["trim_c"]))
		_pl_img.set_pixel(x, y + ROW_ACCENT, _opaque(e["accent_c"]))
		var from: PackedInt32Array = e["practice_from"]
		for k in PRACTICES:
			var lender: Dictionary = _by_id.get(from[k], e) if from[k] >= 0 else e
			_pl_img.set_pixel(x, y + ROW_LENDER + k, _opaque(lender["trim_c"]))
		var pat: int = _pattern.get(id, FIELDS_IRREGULAR)
		_pl_img.set_pixel(x, y + ROW_STYLE, Color(1.0 if pat == FIELDS_STRIPS else 0.0, 1.0 if pat == FIELDS_GRID else 0.0, 0.0, 1.0))
	people_look.update(_pl_img)
	serial += 1


func _sync_groups(groups: Array) -> void:
	_scratch_groups.resize(0)
	for g in groups:
		_scratch_groups.append(int(g["id"]))
		_scratch_groups.append(int(g.get("people", -1)))
	if _scratch_groups == _group_sig:
		return
	_group_sig = _scratch_groups.duplicate()
	_vp_img.fill(Color(0, 0, 0))
	for g in groups:
		var gid := int(g["id"]) % (FOOD_W * FOOD_W)
		var v := clampi(int(g.get("people", -1)) + 1, 0, 65535)
		_vp_img.set_pixel(gid % FOOD_W, gid / FOOD_W, Color((v & 255) / 255.0, (v >> 8) / 255.0, 0.0))
	village_people.update(_vp_img)


static func _opaque(c: Color) -> Color:
	return Color(c.r, c.g, c.b, 1.0)


# --- What the layout asks ----------------------------------------------------------------

func has_look(people: int) -> bool:
	return _by_id.has(people)


# The roof form (Roof) of a people's buildings; the gable where it has no look.
func roof_form(people: int) -> int:
	return int((_by_id.get(people, {}) as Dictionary).get("roof", Roof.GABLE))


# The wall material (Wall); daub where it has no look.
func wall_kind(people: int) -> int:
	return int((_by_id.get(people, {}) as Dictionary).get("wall", Wall.DAUB))


# The people whose style practice `p`'s works show for `people` (its own where it borrowed none).
func practice_style(people: int, p: int) -> int:
	var e: Dictionary = _by_id.get(people, {})
	if e.is_empty():
		return people
	var from: PackedInt32Array = e["practice_from"]
	return from[p] if p >= 0 and p < from.size() and from[p] >= 0 else people


# Faith markers (a shrine form, a trim motif) hook in here; always -1 in this sprint.
func faith(people: int) -> int:
	return int((_by_id.get(people, {}) as Dictionary).get("faith", -1))


# What a village's layout depends on: roof form and wall material (colours go by texture).
func style_key(people: int) -> int:
	return int(_style.get(people, -1))


# The colour a group's cluster shows from afar: [wall, roof] or empty.
func cluster_colours(people: int) -> Array:
	var e: Dictionary = _by_id.get(people, {})
	if e.is_empty():
		return []
	return [e["wall_c"], e["roof_c"]]


# --- Trait -> colour -------------------------------------------------------------------

static func wall_colour(wall: int, wash: float) -> Color:
	var c: Color = WALL_BASE[clampi(wall, 0, 3)]
	var k := lerpf(0.55, 1.15, clampf(wash, 0.0, 1.0))
	c = Color(minf(c.r * k, 1.0), minf(c.g * k, 1.0), minf(c.b * k, 1.0))
	return c.lerp(CHALK, 0.6 * clampf((wash - 0.6) / 0.4, 0.0, 1.0))


static func roof_colour(roofing: int, hue: float) -> Color:
	var c: Color = ROOF_BASE[clampi(roofing, 0, ROOF_BASE.size() - 1)]
	var warm := sin(hue * TAU) * 0.06
	var k := 0.92 + 0.16 * (0.5 + 0.5 * sin(hue * TAU * 2.0))
	return Color(minf(c.r * (1.0 + warm) * k, 1.0), minf(c.g * k, 1.0), minf(c.b * (1.0 - warm) * k, 1.0))


static func pigment(hue: float, k: float) -> Color:
	var h := fposmod(hue, 1.0)
	var c: Color = PIGMENTS[0][1]
	for i in PIGMENTS.size() - 1:
		var a: Array = PIGMENTS[i]
		var b: Array = PIGMENTS[i + 1]
		if h <= float(b[0]):
			c = (a[1] as Color).lerp(b[1], (h - float(a[0])) / (float(b[0]) - float(a[0])))
			break
	return Color(minf(c.r * k, 1.0), minf(c.g * k, 1.0), minf(c.b * k, 1.0))


static func trim_colour(hue: float, trim_light: float) -> Color:
	var tl := clampf(trim_light, 0.0, 1.0)
	var c := pigment(hue, lerpf(0.28, 1.6, tl))
	c = c.lerp(SOOT, 0.35 * (1.0 - smoothstep(0.0, 0.2, tl)))
	return c.lerp(CHALK, 0.5 * clampf((tl - 0.7) / 0.3, 0.0, 1.0))
