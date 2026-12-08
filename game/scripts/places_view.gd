# Sprint 13: the places the people made, close up and regional, drawn with
# the scenery models (game/assets/art). Every model here stands for state the
# snapshot carries, or dresses it without claiming more:
#
# Signals (bound to state, as true as the snapshot):
# - A village's buildings follow its level (the core's settlement level):
#   farmsteads a hut, a hamlet three, a village six and a hall, a town ten,
#   a hall and a warehouse. Granaries only where they farm (worn where the
#   stores are nearly gone); pens where they herd.
# - Lights at night only where people live; an amber roof where the year
#   ahead looks thin, red and breathing where they are hungry (the shader
#   reads each village's outlook from a small texture by its id, so a change
#   of outlook does not lay the village out again); huts, granaries and pens
#   worn where the stores are nearly gone.
# - Fields only around farming villages, ripening with the society's own
#   season (green, ripe, then stubble and stooks in the lean season), and
#   thin where the crop is poor (texture G).
# - A harbour with open sea trade has boats moored at its jetty, rocking,
#   with goods on the quay; a harbour without (idle, or its crossing closed
#   by storms) has its boats drawn up on the shore, still.
# - Open land routes are laid as roads: a track, or paved where the route
#   carries much, each way once however many routes share it (the coloured
#   line and its moving goods stay the trade's own mark; the road says only
#   that the way is used).
# - Old village sites (Sprint 8) are ruins in a ring on their bare ground;
#   villages left or burned in a raid stand roofless (grey, or charred), and
#   sink and grow over in the forty years their mark fades.
# Scenery (decoration that claims nothing): baskets, rope coils and
# woodpiles; drystone field walls, and terraces where the land is high;
# the jetty's posts.
#
# Everything is grouped in chunks (a village and its land, the old sites,
# the harbours, about 40 km of road). Each instance draws at LOD0, at LOD1
# or not at all by its own distance from the camera (the shader's lod_near
# and lod_far); only the chunks near the camera are in the LOD0 buffers.
# The layout and the uploads run a little a frame: a long frame lets the GPU
# lower its clock, and the frames after it pay for that.
class_name PlacesView
extends Node3D

const BANDS := [90.0, 1100.0]       # km from the camera: LOD0, LOD1
const ROAD_BANDS := [70.0, 220.0]
const NEAR_IN := 1.5                # a chunk joins the near buffers inside this many times its LOD0 distance
const NEAR_OUT := 1.9               # and leaves them beyond this
const UPLOAD_US := 1500             # LOD1 buffer uploads a frame after a layout (µs)
const ROAD_STEP_KM := 1.2           # one road model (10 m at the diorama scale)
const ROAD_CHUNK_KM := 40.0         # roads are grouped in chunks of about this size
const PAVED_TRAFFIC := 300.0        # a route carrying this much a year is paved
const SYNC_S := 1.5                 # while time runs, the layout follows the snapshot at most this often
const WORK_US := 1000               # layout work a frame while time runs (µs)
const WORK_US_PAUSED := 12000       # and once it has been stopped for PAUSED_MS
const PAUSED_MS := 1000             # (the core stops for a frame at some events)
# The places draw larger than the scenery's diorama scale, layout and models
# alike, so a village reads among the trees from the regional view.
const PLACE_SCALE := 2.4
const DRY_MIN_M := 1.5              # land is where the drawn ground stands this far above the sea

const INHABITED := 1
const LEAN := 2
const HUNGRY := 4
const BURNED := 8
const ABANDONED := 16
const BOB := 64
const SWAY := 128
const GROWING := 512                # a field's standing crop (shown while the season grows it)
const HARVEST := 1024               # its stubble and stooks (shown in the lean season)
const FOOD := 2048                  # a village building: its food outlook is read from village_food by its group id (the seed's integer part)
const FOOD_W := 256                 # village_food is FOOD_W x FOOD_W, one texel a group id

const HUTS := [1, 3, 6, 10]
const FIELDS := [3, 5, 8, 12]

var main: Node
var view: Node                      # the society view
var _mmi := {}                      # "<family>/<variant>/<LOD>" -> MultiMeshInstance3D
var _chunks: Array = []             # [{centre: Vector3, items: {"family/variant": PackedFloat32Array}, road: bool}]
var _key := ""
var _ms := 0
var _near := {}                     # chunk id -> true: the chunks in the near (LOD0) buffers
var _by_key := {}                   # "family/variant" -> the chunks that hold it (for the LOD1 buffers)
var _near_by_key := {}              # and the near chunks that hold it (for the LOD0 buffers)
var _pending: Array = []            # mesh keys still to upload after a layout
var _biomes := PackedByteArray()    # texture B, fetched again when the ground changes
var _biomes_geo := ""
var _ranges_km := -1.0
var _scan_ms := 0
var _paused_ms := -1                # when time stopped (msec), or -1 while it runs
var _planet_km := 6371.0
var _road_cache := {}               # edge key -> PackedVector3Array (its placed sub-points)
var _road_geo := ""
var _slots := {}                    # slot (a village, a road, the harbours, the marks) -> {sig, chunks}
var _jobs: Array = []               # slots to lay out again: [slot, sig, kind, data, distance, ...]
var _ctx := {}                      # the snapshot's pieces the jobs use
var _chunks_dirty := false
var _serial := 0
var _mk_sig := {}                   # mesh key -> the chunks its buffer holds
var enabled := true
var instances_drawn := 0
var harbours := {}                  # group id -> "busy" | "idle" (for captures and checks)
var _seen_version := -1
var _due := {}                      # the latest snapshot, checked on the frame after it arrived
var _due_frame := 0
var _layout_due := {}               # a snapshot to lay out, on the frame after it was checked
var _layout_frame := 0
var _food_img: Image
var _food_tex: ImageTexture
var _food_key := ""
var _sites_changed := false         # a village moved off the water: the pointer's places follow


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "Places"
	SceneryAssets.load_all()
	var built := SceneryAssets.material(main, 1)
	_food_img = Image.create(FOOD_W, FOOD_W, false, Image.FORMAT_R8)
	_food_tex = ImageTexture.create_from_image(_food_img)
	built.set_shader_parameter("village_food", _food_tex)
	var fields := SceneryAssets.material(main, 2)
	var stone := SceneryAssets.material(main, 3)
	var moored := SceneryAssets.material(main, 4)
	for key in SceneryAssets.keys():
		var fam: String = key.get_slice("/", 0)
		if key.ends_with("CARD") or fam.begins_with("tree_") or fam == "boulders":
			continue
		var mat: ShaderMaterial = stone
		if fam in ["hut", "hall", "granary", "warehouse", "seats"]:
			mat = built
		elif fam == "crop_field":
			mat = fields
		elif fam == "boats":
			mat = moored
		_make(key, mat)


func _make(key: String, mat: ShaderMaterial) -> void:
	var inst := MultiMeshInstance3D.new()
	inst.name = key.replace("/", "_")
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = false
	mm.use_custom_data = true
	mm.mesh = SceneryAssets.mesh(key)
	inst.multimesh = mm
	inst.material_override = mat
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF  # the shading carries the form; shadows cost too much here
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	_mmi[key] = inst


func clear() -> void:
	_chunks.clear()
	_slots.clear()
	_jobs.clear()
	_key = ""
	_due = {}
	_layout_due = {}
	_near.clear()
	_by_key.clear()
	_near_by_key.clear()
	_pending.clear()
	_biomes_geo = ""
	_road_cache.clear()
	_mk_sig.clear()
	_food_key = ""
	harbours.clear()
	view.village_sites.clear()
	for k in _mmi:
		(_mmi[k] as MultiMeshInstance3D).multimesh.instance_count = 0
	instances_drawn = 0


func forget_layout() -> void:
	_key = ""


func active() -> bool:
	return enabled and main.region_view.active


# --- Layout (with the snapshot) -------------------------------------------------------

# Takes the snapshot; the work runs on the frames after it (_process), since
# the frame a snapshot arrives on is already the heaviest of all.
func sync(state: Dictionary) -> void:
	if not active():
		if _chunks.size() > 0:
			clear()
		_due = {}
		_layout_due = {}
		return
	_due = state
	_due_frame = Engine.get_process_frames()


# The frame after a snapshot: the food outlook, and whether the layout must change.
func _check(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var groups: Array = so.get("groups", [])
	_sync_food(groups)
	# What the layout depends on (the season is the shader's: the fields show it).
	var key := PackedStringArray([_geo(so), str(so.get("marks", []).size()), str(int(float(state.get("era_years", 0.0)) / 2.0))])
	for r in view.trade.routes_cache:
		if r.get("open", false):
			key.append("%d>%d%s" % [int(r["from"]), int(r["to"]), "s" if float(r.get("sea_days", 0.0)) > 0.0 else ""])
	for g in groups:
		key.append(_village_sig(g))
	var k := "|".join(key)
	if k == _key:
		return
	if _key != "" and not state.get("paused", false) and Time.get_ticks_msec() - _ms < SYNC_S * 1000.0:
		return
	_key = k
	_ms = Time.get_ticks_msec()
	_planet_km = state.get("params", {}).get("radius_km", 6371.0)
	if _planet_km != _ranges_km:
		_ranges_km = _planet_km
		_set_ranges()
	# The plan itself on the next frame again.
	_layout_due = state
	_layout_frame = Engine.get_process_frames()


# Each village's food outlook for the shader: 0 enough, 1 lean, 2 hungry (by group id).
func _sync_food(groups: Array) -> void:
	var outlook := PackedInt32Array()
	for g in groups:
		var fl := _state_flags(g)
		outlook.append(int(g["id"]) * 4 + (2 if fl & HUNGRY else (1 if fl & LEAN else 0)))
	var k := str(hash(outlook))
	if k == _food_key:
		return
	_food_key = k
	_food_img.fill(Color(0, 0, 0))
	for v in outlook:
		var id := (v >> 2) % (FOOD_W * FOOD_W)
		_food_img.set_pixel(id % FOOD_W, id / FOOD_W, Color((v & 3) / 3.0, 0, 0))
	_food_tex.update(_food_img)


func _geo(so: Dictionary) -> String:
	return "%s|%.1f|%.3f|%d|%d" % [str(main.region_view.center), main.region_view.radius_km, main.globe.exaggeration_now,
		int(so.get("land_serial", 0)), view.river_mask.serial]


# What a village's models depend on: its place, level, way of life and stores
# (its food outlook is the shader's: _sync_food).
static func _village_sig(g: Dictionary) -> String:
	return "%d:%d:%d:%d:%d:%d:%d" % [int(g["id"]), int(g.get("level", 2)), int(g.get("way", 0)), int(g["cell"]),
		int(g.get("above_flood", false)), int(float(g.get("stores_years", 1.0)) < 0.08), _culture_sig(g)]


# Knowledge travels: what the village's culture puts on the ground (_culture).
static func _culture_sig(g: Dictionary) -> int:
	return int(g.get("practices", 0)) | int(g.get("stone", 0)) << 5 | int(g.get("beliefs", 0)) << 10 \
		| int(g.get("polity", 0)) << 14 | int(g.get("seat", false)) << 16


static func _state_flags(g: Dictionary) -> int:
	var f := INHABITED
	if float(g.get("hunger", 0.0)) > 0.1:
		f |= HUNGRY
	elif float(g.get("food_year", 1.0)) < 0.95:
		f |= LEAN
	return f


static func _hash(a: int, b: int) -> float:
	var h := (a * 73856093) ^ (b * 19349663) ^ 0x5bd1e995
	h = (h ^ (h >> 13)) * 1274126177
	h = h ^ (h >> 16)
	return float(h & 0xFFFF) / 65535.0


# One item to place: where (a direction), its model, its scale and facing, and what it shows.
class Item:
	var key: String
	var dir: Vector3
	var scale: float
	var face: Vector3     # a direction it faces (its door, its bow), or ZERO for its yaw
	var yaw: float
	var cell: int
	var biome: int
	var seed: float
	var flags: float
	var lift_m := 0.0     # model metres up (boats on the water, posts in it)
	var tilt := 0.0       # radians about its length (boats drawn up on a shore)


# Plans the layout: each village, the harbours, the old sites and raided
# villages, and each road is a slot with a signature of what it depends on.
# A slot whose signature changed is laid out again by a job; the jobs run a
# few milliseconds a frame (_work), and until a slot's job has run its old
# models stand.
func _layout(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var now: float = state.get("era_years", 0.0)
	var geo := _geo(so)
	var pairs := TradeView.pairs_of(view.trade.routes_cache, now)
	var want := {}                  # slot -> [signature, kind, data, centre]
	for g in so.get("groups", []):
		var c := SocietyView.village_direction(g).normalized()
		want["g%d" % int(g["id"])] = ["%s|%s" % [geo, _village_sig(g)], "village", g, c]
	# Harbours with the sea routes, open or closed; the marks with their age.
	var sea := PackedStringArray()
	var land := PackedStringArray()     # the open land routes, by their surface: the roads
	for k in pairs:
		var p: Dictionary = pairs[k]
		if p["sea"]:
			sea.append("%s:%d" % [k, int(p["open"])])
		elif p["open"] and (p["path"] as PackedVector3Array).size() >= 2:
			land.append("%s:%d:%d" % [k, hash(p["path"]), int(float(p["traffic"]) >= PAVED_TRAFFIC)])
	sea.sort()
	land.sort()
	want["roads"] = ["%s|%s" % [geo, ",".join(land)], "roads", null, main.region_view.target]
	want["harbours"] = ["%s|%s" % [geo, ",".join(sea)], "harbours", null, main.region_view.target]
	want["marks"] = ["%s|%d|%d" % [geo, so.get("marks", []).size(), int(now / 2.0)], "marks", null, main.region_view.target]
	for slot in _slots.keys():
		if not want.has(slot):
			_slots.erase(slot)
			_chunks_dirty = true
	_jobs.clear()
	var target: Vector3 = main.region_view.target
	for slot in want:
		var w: Array = want[slot]
		if not _slots.has(slot) or _slots[slot]["sig"] != w[0]:
			_jobs.append([slot, w[0], w[1], w[2], target.distance_to(w[3])])
	_jobs.sort_custom(func(a, b): return a[4] < b[4])  # nearest the view first
	if _jobs.is_empty() and not _chunks_dirty:
		return
	if geo != _biomes_geo:
		_biomes_geo = geo
		_biomes = main.sim.get_texture_b()
	_ctx = {"so": so, "now": now, "unit": SceneryAssets.KM_PER_M * PLACE_SCALE / _planet_km,
		"biomes": _biomes, "pairs": pairs}
	# The jobs run from the next frame (_process).


# Runs layout jobs for a few milliseconds (more while time is stopped, so a
# paused view is complete within a few frames).
func _work() -> void:
	var t0 := Time.get_ticks_usec()
	var stopped := _paused_ms >= 0 and Time.get_ticks_msec() - _paused_ms >= PAUSED_MS
	var budget := WORK_US_PAUSED if stopped else WORK_US
	var ran := false
	while not _jobs.is_empty() and Time.get_ticks_usec() - t0 < budget:
		var j: Array = _jobs[0]
		# A village takes a fraction of the budget; the other jobs take one or a few
		# milliseconds, so they start only at the top of a frame.
		if ran and String(j[2]) != "village":
			break
		var items: Array = []       # [chunk, Item]
		var list: Array = []
		var unit: float = _ctx["unit"]
		var biomes: PackedByteArray = _ctx["biomes"]
		match String(j[2]):
			"village":
				var g: Dictionary = j[3]
				var c := _site_of(g)
				var h: PackedFloat32Array = main.sim.map_samples(PackedVector3Array([c])).get("height_m", PackedFloat32Array())
				var chunk := _chunk(c, {}, false)
				_village(items, chunk, g, c, h[0] if h.size() > 0 else 100.0, unit, biomes)
				items = _on_land(items)
				list = [chunk]
			"harbours":
				harbours.clear()
				_harbours(_ctx["pairs"], items, biomes, unit, list)
			"marks":
				_marks(_ctx["so"], _ctx["now"], items, biomes, unit, list)
				items = _on_land(items)
			"roads":
				# The roads are laid in pieces across frames.
				if not _roads_part(j, t0, budget):
					break
				list = j[7]
		_jobs.pop_front()
		ran = true
		_place(items)
		if _sites_changed:
			_sites_changed = false
			view.refresh_settlements()
		_slots[j[0]] = {"sig": j[1], "chunks": list}
		_chunks_dirty = true
	# The buffers are rebuilt once the jobs are done, on a frame of its own (until
	# then the old models stand).
	if _chunks_dirty and _jobs.is_empty() and not ran:
		_chunks_dirty = false
		var all: Array = []
		for slot in _slots:
			all.append_array(_slots[slot]["chunks"])
		_chunks = all
		_assign_bands(true)
	main._prof("places_work", t0)


# A chunk: what it holds, where (its distance picks its band), and a serial that names it.
func _chunk(centre: Vector3, items: Dictionary, road: bool) -> Dictionary:
	_serial += 1
	return {"centre": centre, "items": items, "road": road, "id": _serial}


# A village's models: buildings by its level and way of life, stores, pens and fields.
func _village(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, h_here: float, unit: float, biomes: PackedByteArray) -> void:
	var f := RegionView.frame_at(c)
	var id := int(g["id"])
	var cell := int(g["cell"])
	var biome := SceneryView._biome(biomes, cell)
	if biome < 0:
		biome = 8
	var level := clampi(int(g.get("level", 2)), 0, 3)
	var way := int(g.get("way", 0))
	var flags := INHABITED | FOOD
	var empty := float(g.get("stores_years", 1.0)) < 0.08
	var rot := _hash(id, 1) * TAU
	# Buildings: a hall at the heart, huts in a loose ring facing it.
	var n_huts: int = HUTS[level]
	if way == 0:
		n_huts = maxi(1, n_huts - 1)
	if g.get("seat", false):
		# A chief's seat: the great hall stands where the village hall would.
		items.append([chunk, _item("seats/chief_hall", c, f, 0.0, 0.0, unit * 1.0, rot, cell, biome, id, INHABITED)])
	elif level >= 2:
		items.append([chunk, _fed(_item("hall/settled", c, f, 0.0, 0.0, unit * 1.0, rot, cell, biome, id, flags), id)])
	var ring := 0.9 + 0.32 * n_huts
	for k in n_huts:
		var a := rot + TAU * (float(k) + 0.35 * _hash(id, k + 7)) / n_huts
		var r := ring * (0.75 + 0.5 * _hash(id, k + 31)) if level >= 1 else 0.0
		var variant := "worn" if empty and _hash(id, k + 53) < 0.6 else "settled"
		var it := _fed(_item("hut/" + variant, c, f, cos(a) * r, sin(a) * r, unit * lerpf(0.9, 1.12, _hash(id, k)), 0.0, cell, biome, id * 31 + k, flags), id)
		it.face = c
		items.append([chunk, it])
		if k % 2 == 0:
			items.append([chunk, _item("harbour_props/basket", c, f, cos(a) * (r + 0.55), sin(a) * (r + 0.55), unit, a, cell, biome, k, 0)])
	# Stores: granaries where they farm; worn when the stores are nearly gone.
	if way == 1:
		var n_gran: int = [1, 1, 2, 3][level]
		for k in n_gran:
			var a := rot + PI + 0.7 * k
			var r := ring + 0.7
			items.append([chunk, _fed(_item("granary/" + ("worn" if empty else "settled"), c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id + k, flags), id)])
	# Pens where they herd (and one at a farming village of some size).
	var n_pens: int = [1, 2, 3, 4][level] if way == 2 else (1 if way == 1 and level >= 2 else 0)
	for k in n_pens:
		var a := rot + 2.2 + 1.1 * k
		var r := ring + 1.8 + 0.6 * k
		items.append([chunk, _item("livestock_pen/" + ("worn" if empty else "settled"), c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id + 7 * k, 0)])
	# Fields around farming villages, by the society's season; walls and terraces between some.
	if way == 1:
		var n_fields: int = FIELDS[level]
		var high := h_here > 900.0
		for k in n_fields:
			var a := rot + TAU * (float(k) + 0.5 * _hash(id, k + 71)) / n_fields
			var r := ring + 2.6 + 2.2 * _hash(id, k + 91) + 0.9 * (k % 2)
			var fx := cos(a) * r
			var fy := sin(a) * r
			var fs := unit * 0.6 * lerpf(0.85, 1.1, _hash(id, k + 3))
			if _hash(id, k + 113) < 0.15:
				# Resting this year (the land's patchwork keeps a share fallow).
				items.append([chunk, _item("crop_field/fallow", c, f, fx, fy, fs, a + PI * 0.5, cell, biome, id + k, 0)])
			else:
				# The standing crop and its stubble share a place; the shader shows the one
				# the society's season calls for (scenery.gdshader).
				items.append([chunk, _item("crop_field/ripe", c, f, fx, fy, fs, a + PI * 0.5, cell, biome, id + k, GROWING)])
				items.append([chunk, _item("crop_field/harvested", c, f, fx, fy, fs, a + PI * 0.5, cell, biome, id + k, HARVEST)])
			if level >= 1 and k % 2 == 1:
				var wall := "walls/terrace_step" if high else "walls/field_wall"
				var wr := r + 1.0
				items.append([chunk, _item(wall, c, f, cos(a) * wr, sin(a) * wr, unit, a + PI * 0.5, cell, biome, k, 0)])
		if level >= 2 and not (int(g.get("practices", 0)) & (1 << PALISADES)):
			var ga := rot + PI * 1.5
			items.append([chunk, _item("walls/gate_wall", c, f, cos(ga) * (ring + 1.2), sin(ga) * (ring + 1.2), unit, ga + PI * 0.5, cell, biome, 3, 0)])
	_culture(items, chunk, g, c, f, ring, rot, unit, cell, biome)


# Knowledge travels: a village shows what its people do, believe and how they
# decide, so the player reads it from the ground (sim/culture.h). Nothing is
# drawn for what a village only knows of: only what it uses.
const GRANARIES := 0
const CANALS := 1
const PLOUGH := 2
const PALISADES := 3
const DRYING := 4
const RUN_M := 8.0                   # one palisade or wall model's length

func _culture(items: Array, chunk: Dictionary, g: Dictionary, c: Vector3, f: Array, ring: float, rot: float, unit: float,
		cell: int, biome: int) -> void:
	var id := int(g["id"])
	var used := int(g.get("practices", 0))
	var stone := int(g.get("stone", 0))
	var beliefs := int(g.get("beliefs", 0))
	var level := clampi(int(g.get("level", 2)), 0, 3)
	var way := int(g.get("way", 0))
	# The palisade (or a drystone wall where timber is short) rings the huts, a gate toward the fields' gap.
	if used & (1 << PALISADES):
		var wall_r := ring + 1.2
		var run_km := RUN_M * SceneryAssets.KM_PER_M
		var n := maxi(6, ceili(TAU * wall_r / run_km))
		var ga := rot + PI * 1.5
		var kind := "defences/stone_wall" if stone & (1 << PALISADES) else "defences/palisade"
		var s := TAU * wall_r / (float(n) * run_km)  # stretch the runs to close the ring
		for k in n:
			var a := ga + TAU * float(k) / n
			var key := kind
			if k == 0 and kind == "defences/palisade":
				key = "defences/palisade_gate"
			items.append([chunk, _item(key, c, f, cos(a) * wall_r, sin(a) * wall_r, unit * s, a, cell, biome, id + k, 0)])  # along the ring
	# Canals: channels led out from the river through the fields, in lines of runs.
	if used & (1 << CANALS) and way == 1:
		for j in [0, 1, 2].slice(0, 1 + mini(level, 2)):
			var a := rot + 0.4 + TAU * float(j) / 3.0
			for k in 4:
				var r := ring + 2.2 + float(k) * 10.0 * SceneryAssets.KM_PER_M
				items.append([chunk, _item("works/canal", c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j * 5 + k, 0)])  # out from the huts
	# The plough at work in the fields.
	if used & (1 << PLOUGH) and way == 1:
		for j in mini(level, 2) + 1:
			var a := rot + 1.3 + 2.1 * j
			var r := ring + 3.6 + 1.4 * _hash(id, j + 201)
			items.append([chunk, _item("works/plough_team", c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j, 0)])
	# Fish racks by the huts.
	if used & (1 << DRYING):
		for j in 1 + mini(level, 2):
			var a := rot + 0.9 + 0.8 * j
			var r := ring + 0.4
			items.append([chunk, _item("works/drying_rack", c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j, 0)])
	# Stores kept against the lean years: a row of raised stores, or clay ones where timber is short.
	if used & (1 << GRANARIES):
		var store := "seats/clay_store" if stone & (1 << GRANARIES) else "seats/raised_store"
		for j in 1 + level:
			var a := rot + PI - 0.55 - 0.42 * j
			var r := ring + 0.45
			items.append([chunk, _item(store, c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + j, 0)])
	# What they believe, set up where all can see it, beside the huts.
	const SHRINES := ["shrines/river_posts", "shrines/ancestor_stones", "shrines/feast_ground", "shrines/war_poles"]
	for b in SHRINES.size():
		if beliefs & (1 << b):
			var a := rot + 0.35 + 1.55 * b
			var r := ring * 0.55 + 0.4
			items.append([chunk, _item(SHRINES[b], c, f, cos(a) * r, sin(a) * r, unit, a + PI * 0.5, cell, biome, id + b, 0)])
	# How they decide: the elders' ring in each village of some size (a chief's seat has its hall).
	if int(g.get("polity", 0)) == 1 and level >= 1:
		var a := rot + PI * 0.75
		var r := ring * 0.5
		items.append([chunk, _item("seats/council_ring", c, f, cos(a) * r, sin(a) * r, unit, a, cell, biome, id, 0)])


# Old village sites: ruins in a ring on their bare ground (Sprint 8's ring);
# villages left or burned in a raid (Sprint 7's marks), roofless.
func _marks(so: Dictionary, now: float, items: Array, biomes: PackedByteArray, unit: float, list: Array) -> void:
	for m in so.get("marks", []):
		var kind := int(m["kind"])
		var at: Vector3 = (m["direction"] as Vector3).normalized()
		var f := RegionView.frame_at(at)
		var mcell := int(m.get("cell", -1))
		var mb := SceneryView._biome(biomes, mcell)
		if mb < 0:
			mb = 8
		var chunk := _chunk(at, {}, false)
		list.append(chunk)
		if kind == 2:
			var site_key := int(m.get("cell", 0))
			for k in SocietyView.FOOTINGS_PER_SITE:
				var a := TAU * float(k) / SocietyView.FOOTINGS_PER_SITE + 0.37 * float(site_key % 7)
				var ring_km := (2.6 + 0.8 * sin(float(site_key + 3 * k))) / PLACE_SCALE  # on Sprint 8's bare ring
				var ruin: String = ["ruins/overgrown_foundation", "ruins/collapsed_wall", "ruins/overgrown_foundation", "ruins/fallen_hearth"][k % 4]
				var it := _item(ruin, at, f, cos(a) * ring_km, sin(a) * ring_km, unit * 1.2, a + PI * 0.5, mcell, mb, site_key + k, float(ABANDONED) + 0.6)
				items.append([chunk, it])
		else:
			# A village left (1) or burned (0) in a raid: roofless, sinking as its mark fades.
			var age := clampf((now - float(m.get("years", now))) / 40.0, 0.0, 0.999)
			var fl := float(BURNED if kind == 0 else ABANDONED) + age
			var mk := int(m.get("cell", 0))
			for k in 4:
				var a := _hash(mk, k) * TAU
				var r := (0.6 + 1.4 * _hash(mk, k + 9)) / PLACE_SCALE
				items.append([chunk, _item("hut/abandoned", at, f, cos(a) * r, sin(a) * r, unit, a, mcell, mb, k, fl)])
			items.append([chunk, _item("granary/abandoned", at, f, 0.75, -0.25, unit, 0.4, mcell, mb, 5, fl)])
			items.append([chunk, _item("livestock_pen/abandoned", at, f, -1.1, 0.5, unit, 1.1, mcell, mb, 6, fl)])


# Harbours where the sea routes make landfall (the last dry point of a route's
# way before the water, at each end): busy while the route is open, idle when
# it has lately closed (TradeView.pairs_of keeps closed routes a while).
func _harbours(pairs: Dictionary, items: Array, biomes: PackedByteArray, unit: float, list: Array) -> void:
	var landings := {}              # land cell -> {"land", "sea", "group", "busy", "amount"}
	for k in pairs:
		var p: Dictionary = pairs[k]
		if not p["sea"]:
			continue
		var path: PackedVector3Array = p["path"]
		var wet: PackedByteArray = p["wet"]
		var n := mini(path.size(), wet.size())
		var first := -1
		var last := -1
		for i in n:
			if wet[i] == 1:
				if first < 0:
					first = i
				last = i
		if first < 1 or last < 0 or last + 1 >= n:
			continue
		var ga := _group_of(int(p["a"]))
		var gb := _group_of(int(p["b"]))
		var start_is_a := ga.is_empty() or gb.is_empty() or 			path[0].distance_to(SocietyView.village_direction(ga)) <= path[0].distance_to(SocietyView.village_direction(gb))
		for end in [[path[first - 1], path[first], ga if start_is_a else gb], [path[last + 1], path[last], gb if start_is_a else ga]]:
			var land: Vector3 = (end[0] as Vector3).normalized()
			var key: int = main.sim.cell_at(land)
			var e: Dictionary = landings.get(key, {"land": land, "sea": (end[1] as Vector3).normalized(), "group": end[2],
				"busy": false, "amount": 0.0})
			e["busy"] = e["busy"] or p["open"]
			e["amount"] = float(e["amount"]) + float(p["traffic"])
			landings[key] = e
	if landings.is_empty():
		return
	# The shore itself: the last dry sample from the landing point toward the water.
	var dirs := PackedVector3Array()
	for key in landings:
		var e: Dictionary = landings[key]
		for s in 9:
			dirs.append((e["land"] as Vector3).slerp(e["sea"], s / 8.0))
	var h: PackedFloat32Array = main.sim.map_samples(dirs).get("height_m", PackedFloat32Array())
	var li := 0
	for key in landings:
		var e: Dictionary = landings[key]
		var shore: Vector3 = e["land"]
		for s in 9:
			var at := li * 9 + s
			if at < h.size() and h[at] > 0.5:
				shore = dirs[at]
		li += 1
		var f := RegionView.frame_at(shore)
		var to_sea: Vector3 = (e["sea"] as Vector3) - shore
		var toward := Vector2(to_sea.dot(f[2]), to_sea.dot(f[1])).normalized()
		if toward == Vector2.ZERO:
			continue
		var g: Dictionary = e["group"]
		var id := int(g.get("id", key))
		var chunk := _chunk(shore, {}, false)
		list.append(chunk)
		var cell: int = key
		var biome := SceneryView._biome(biomes, cell)
		if biome < 0:
			biome = 8
		_harbour(items, chunk, id, shore, f, toward, e["busy"], e["amount"], unit, cell, biome, clampi(int(g.get("level", 1)), 0, 3))


func _group_of(id: int) -> Dictionary:
	for g in main.state.get("society", {}).get("groups", []):
		if int(g["id"]) == id:
			return g
	return {}


func _harbour(items: Array, chunk: Dictionary, id: int, c: Vector3, f: Array, toward: Vector2, busy: bool, amount: float,
		unit: float, cell: int, biome: int, level: int) -> void:
	var side := Vector2(-toward.y, toward.x)
	harbours[id] = "busy" if busy else "idle"
	# The jetty runs from the shore out into the water.
	var shore := toward * 0.15
	for k in 5:
		var p := shore + toward * (0.45 * k) + side * 0.25
		var post := _item("harbour_props/dock_post", c, f, p.x, p.y, unit * 1.4, 0.0, cell, biome, k, 0)
		items.append([chunk, post])
		var p2 := shore + toward * (0.45 * k) - side * 0.25
		items.append([chunk, _item("harbour_props/dock_post", c, f, p2.x, p2.y, unit * 1.4, 0.0, cell, biome, k + 5, 0)])
	if busy:
		# Boats moored along the jetty, on the water, rocking; goods on the quay.
		var n := clampi(1 + int(log(1.0 + amount) / log(10.0)), 1, 4)
		for k in n:
			var p := shore + toward * (0.6 + 0.55 * k) + side * (0.75 if k % 2 == 0 else -0.75)
			var b := _item("boats/moored", c, f, p.x, p.y, unit * 1.1, 0.0, -1, biome, id + k, float(BOB))
			b.face = _offset(c, f, p.x + toward.x, p.y + toward.y)
			b.lift_m = 0.2
			items.append([chunk, b])
		for k in 3:
			var q := shore - toward * 0.5 + side * (0.4 * k - 0.4)
			items.append([chunk, _item("harbour_props/rope_coil" if k != 1 else "harbour_props/basket", c, f, q.x, q.y, unit * 1.3, k, cell, biome, k, 0)])
		if level >= 1:
			var w := shore - toward * 1.4 + side * 1.2
			var wh := _item("warehouse/settled", c, f, w.x, w.y, unit, 0.0, cell, biome, id, INHABITED)
			wh.face = _offset(c, f, shore.x, shore.y)
			items.append([chunk, wh])
	else:
		# Idle: the boats drawn up on the shore, still.
		for k in 2:
			var p := shore - toward * (0.7 + 0.2 * k) + side * (1.0 + 0.9 * k)
			var b := _item("boats/rowing" if k == 0 else "boats/moored", c, f, p.x, p.y, unit, 0.0, -1, biome, id + k, 0)
			b.face = _offset(c, f, p.x + side.x, p.y + side.y)
			b.tilt = 0.18
			items.append([chunk, b])
		if level >= 3:
			var w := shore - toward * 1.4 + side * 1.2
			var wh := _item("warehouse/worn", c, f, w.x, w.y, unit, 0.0, cell, biome, id, 0)  # unlit: nobody works an idle quay
			wh.face = _offset(c, f, shore.x, shore.y)
			items.append([chunk, wh])


# A village building: the shader reads its food outlook by the group id, kept in the seed's integer part.
static func _fed(it: Item, id: int) -> Item:
	it.seed += float(id % (FOOD_W * FOOD_W))
	return it


# A direction east (x) and north (y) of a place, in layout km (km at PLACE_SCALE).
func _offset(c: Vector3, f: Array, x: float, y: float) -> Vector3:
	return (c + ((f[2] as Vector3) * x + (f[1] as Vector3) * y) * PLACE_SCALE / _planet_km).normalized()


func _item(key: String, c: Vector3, f: Array, x: float, y: float, s: float, yaw: float, cell: int, biome: int, seed: int, flags: float) -> Item:
	var it := Item.new()
	it.key = key
	it.dir = _offset(c, f, x, y) if (x != 0.0 or y != 0.0) else c
	it.scale = s
	it.face = Vector3.ZERO
	it.yaw = yaw
	it.cell = cell
	it.biome = biome
	it.seed = fposmod(float(seed) * 0.6180339, 1.0)
	it.flags = flags
	return it


# Sprint 14: where a village stands. Its district's centre is on the river by the core's rules
# (and may be on the shore), but the models must not stand in the drawn water: the village moves
# to a bank of the river, the nearer dry one, clear of it by its hall's reach. Remembered for the
# pointer (SocietyView.village_sites), so it finds the village where it is drawn.
const HALL_REACH_KM := 1.9

func _site_of(g: Dictionary) -> Vector3:
	var c0 := SocietyView.village_direction(g).normalized()
	var c := c0
	var rivers: RiverMask = view.river_mask
	if not rivers.is_empty():
		var p := rivers.local_of(c0)
		if rivers.clearance(p) < HALL_REACH_KM:
			var options := rivers.banks(p, HALL_REACH_KM)
			var dirs := PackedVector3Array()
			for o in options:
				dirs.append(rivers.dir_of(o))
			var dry := _dry_points(dirs, 0.0)
			for i in options.size():
				if dry[i]:
					c = dirs[i]
					break
	var id := int(g["id"])
	if view.village_sites.get(id, c0) != c:
		view.village_sites[id] = c
		_sites_changed = true
	elif c == c0:
		view.village_sites.erase(id)
	return c


# Whether each point stands on land as the ground is drawn (above the sea by `margin_m`).
func _dry_points(dirs: PackedVector3Array, margin_m: float) -> PackedByteArray:
	var out := PackedByteArray()
	out.resize(dirs.size())
	if dirs.is_empty():
		return out
	var known: Array = view._known()
	var exag: float = main.globe.exaggeration_now
	var pts: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, exag, true)
	var sea_m := float(main.state.get("params", {}).get("ocean_level_m", 0.0))
	var per_m := exag / (_planet_km * 1000.0)
	for i in dirs.size():
		out[i] = 1 if i < pts.size() and (pts[i].length() - 1.0) / per_m - sea_m >= DRY_MIN_M + margin_m else 0
	return out


static var _reach := {}

# A model's horizontal reach in km as the item draws it (half its widest side, scaled).
func _reach_km(it: Item) -> float:
	var half_m: float = _reach.get(it.key, -1.0)
	if half_m < 0.0:
		var m: Mesh = SceneryAssets.mesh(it.key + "/LOD0")
		half_m = 0.0 if m == null else maxf(m.get_aabb().size.x, m.get_aabb().size.z) * 0.5
		_reach[it.key] = half_m
	return half_m * it.scale * _planet_km


# Only the items on dry ground (a coastal village's ring of fields stops at the shore), by the
# ground as drawn and the model's own reach, and out of the drawn rivers (sprint 14: fields and
# huts stood in the sea and on the river ribbons). A broad model is tested at its centre and four
# points round its edge.
func _on_land(items: Array) -> Array:
	if items.is_empty():
		return items
	var rivers: RiverMask = view.river_mask
	var dirs := PackedVector3Array()
	var spans: Array = []              # [first test point, how many, reach km]
	for e in items:
		var it: Item = e[1]
		var reach := _reach_km(it)
		var first := dirs.size()
		dirs.append(it.dir)
		if reach > 0.3:
			var f := RegionView.frame_at(it.dir)
			for k in 4:
				var a := it.yaw + k * PI * 0.5
				dirs.append((it.dir + ((f[2] as Vector3) * cos(a) + (f[1] as Vector3) * sin(a)) * (reach * 0.85 / _planet_km)).normalized())
		spans.append([first, dirs.size() - first, reach])
	var dry := _dry_points(dirs, 0.0)
	var kept: Array = []
	for i in items.size():
		var sp: Array = spans[i]
		var ok := true
		for k in range(sp[0], sp[0] + sp[1]):
			if dry[k] == 0:
				ok = false
		if ok and not rivers.is_empty():
			var p := rivers.local_of((items[i][1] as Item).dir)
			ok = rivers.clearance(p) >= minf(float(sp[2]) * 0.85, 2.0) + 0.1
		if ok:
			kept.append(items[i])
	return kept


func _place(items: Array) -> void:
	if items.is_empty():
		return
	var dirs := PackedVector3Array()
	for e in items:
		dirs.append((e[1] as Item).dir)
	var known: Array = view._known()
	var pts: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, main.globe.exaggeration_now, true)
	for i in items.size():
		var it: Item = items[i][1]
		var at: Vector3 = pts[i] if i < pts.size() else it.dir
		_append(items[i][0]["items"], it, at)


func _append(store: Dictionary, it: Item, at: Vector3) -> void:
	var up := at.normalized()
	var fwd := Vector3.ZERO
	if it.face != Vector3.ZERO:
		# Toward the place it faces, along the ground.
		var toward := it.face.normalized() - it.dir.normalized()
		fwd = (toward - up * toward.dot(up))
		fwd = fwd.normalized() if fwd.length_squared() > 1e-14 else Vector3.ZERO
	if fwd == Vector3.ZERO:
		var ref := Vector3.UP if absf(up.y) < 0.9 else Vector3.RIGHT
		var e := ref.cross(up).normalized()
		var n := up.cross(e)
		fwd = e * cos(it.yaw) + n * sin(it.yaw)
	var right := up.cross(fwd).normalized()
	var u := up
	if it.tilt != 0.0:
		u = u.rotated(fwd, it.tilt)
		right = right.rotated(fwd, it.tilt)
	var s := it.scale
	var o := at + up * (it.lift_m * s)
	if not store.has(it.key):
		store[it.key] = PackedFloat32Array()
	var a: PackedFloat32Array = store[it.key]
	a.append_array([right.x * s, u.x * s, fwd.x * s, o.x,
		right.y * s, u.y * s, fwd.y * s, o.y,
		right.z * s, u.z * s, fwd.z * s, o.z,
		float(it.cell), float(it.biome), it.seed, it.flags])
	store[it.key] = a


# Lays the roads of the open land routes, each way once however many routes
# share it (their paths run through cell centres, so shared ways have the
# same points), paved where a route over it carries much. A job's data:
# [slot, sig, "roads", null, distance, edges, next edge, chunks, buckets,
# routes, next route, edge list, edge keys]; a few routes, then a few edges at a time; true once
# every road is laid.
func _roads_part(job: Array, t0: int, budget: int) -> bool:
	var known: Array = view._known()
	var geo := "%s|%.1f|%.3f|%d" % [str(known[0]), float(known[1]), main.globe.exaggeration_now,
		int(main.state.get("society", {}).get("land_serial", 0))]
	if geo != _road_geo or _road_cache.size() > 20000:
		_road_geo = geo
		_road_cache.clear()
	if job.size() < 13:
		job.resize(13)                  # (11, 12: the edges and their keys, once gathered)
		job[5] = {}                     # edge key -> [a, b, paved]
		job[6] = 0
		job[7] = []
		job[8] = {}
		var routes: Array = []
		var pairs: Dictionary = _ctx["pairs"]
		for k in pairs:
			if not pairs[k]["sea"] and pairs[k]["open"]:
				routes.append(pairs[k])
		job[9] = routes
		job[10] = 0
	# The ways: each edge between two cells once, paved if any route over it is.
	var edges: Dictionary = job[5]
	var routes: Array = job[9]
	while int(job[10]) < routes.size():
		if Time.get_ticks_usec() - t0 >= budget:
			return false
		var p: Dictionary = routes[job[10]]
		job[10] = int(job[10]) + 1
		var path: PackedVector3Array = p["path"]
		var paved := float(p["traffic"]) >= PAVED_TRAFFIC
		for i in path.size() - 1:
			var ha := hash(path[i])
			var hb := hash(path[i + 1])
			var ek := mini(ha, hb) * 1000003 + maxi(ha, hb)
			if edges.has(ek):
				if paved:
					edges[ek][2] = true
			else:
				edges[ek] = [path[i], path[i + 1], paved]
	if job[11] == null:
		job[11] = edges.values()
		job[12] = edges.keys()
	var all: Array = job[11]
	var keys: Array = job[12]
	var n_edges := all.size()
	var buckets: Dictionary = job[8]
	var unit := SceneryAssets.KM_PER_M / _planet_km
	var i: int = job[6]
	while i < n_edges:
		if Time.get_ticks_usec() - t0 >= budget:
			job[6] = i
			return false
		var e: Array = all[i]
		var ek: int = keys[i]
		var pts: PackedVector3Array
		if _road_cache.has(ek):
			pts = _road_cache[ek]
		else:
			var a := (e[0] as Vector3).normalized()
			var b := (e[1] as Vector3).normalized()
			var n := maxi(1, int(ceil(a.angle_to(b) * _planet_km / ROAD_STEP_KM)))
			var dirs := PackedVector3Array()
			for s in n + 1:
				dirs.append(a.slerp(b, float(s) / n))
			pts = main.sim.surface_points(known[0], known[1], dirs, main.globe.exaggeration_now, true)
			_road_cache[ek] = pts
		if pts.size() >= 2:
			var mid := pts[pts.size() / 2]
			var q := mid * (_planet_km / ROAD_CHUNK_KM)
			var bk := "%d_%d_%d" % [int(floor(q.x)), int(floor(q.y)), int(floor(q.z))]
			if not buckets.has(bk):
				buckets[bk] = [Vector3.ZERO, {}]
			var bucket: Array = buckets[bk]
			bucket[0] = (bucket[0] as Vector3) + mid
			var key := "ways/" + ("paved" if e[2] else "track")
			var pieces: Dictionary = bucket[1]   # key -> [PackedFloat32Array] (joined at the end:
			if not pieces.has(key):              # a packed array read from a dictionary is a copy)
				pieces[key] = []
			for s in pts.size() - 1:
				(pieces[key] as Array).append(_road_segment(pts[s], pts[s + 1], unit))
		i += 1
	job[6] = i
	for bk in buckets:
		var bucket: Array = buckets[bk]
		var items := {}
		var pieces: Dictionary = bucket[1]
		for key in pieces:
			var arr := PackedFloat32Array()
			for piece in pieces[key]:
				arr.append_array(piece)
			items[key] = arr
		(job[7] as Array).append(_chunk((bucket[0] as Vector3).normalized(), items, true))
	return true


# One road model from a to b (stretched along the way; the model is 10 m long).
static func _road_segment(a: Vector3, b: Vector3, unit: float) -> PackedFloat32Array:
	var mid := (a + b) * 0.5
	var up := mid.normalized()
	var along := b - a
	var len_units := along.length()
	if len_units <= 0.0:
		return PackedFloat32Array()
	var fwd := (along - up * along.dot(up)).normalized()
	var right := up.cross(fwd).normalized()
	var s := unit
	var stretch := len_units / (10.0 * unit)
	var o := mid + up * (0.05 * s)
	# Its length along the way (model z after export is Blender's y: along the road).
	return PackedFloat32Array([right.x * s, up.x * s, fwd.x * s * stretch, o.x,
		right.y * s, up.y * s, fwd.y * s * stretch, o.y,
		right.z * s, up.z * s, fwd.z * s * stretch, o.z,
		-1.0, 8.0, 0.5, 0.0])


# --- Bands (as the camera moves) ------------------------------------------------------

func _process(_delta: float) -> void:
	if not active():
		return
	# The frame a snapshot arrives on is already the heaviest: the places wait a frame.
	var version: int = main.state.get("version", -1)
	if version != _seen_version:
		_seen_version = version
		return
	if not main.state.get("paused", false):
		_paused_ms = -1
	elif _paused_ms < 0:
		_paused_ms = Time.get_ticks_msec()
	var frame := Engine.get_process_frames()
	var laid_out := false
	if not _due.is_empty() and frame > _due_frame:
		var t1 := Time.get_ticks_usec()
		var st := _due
		_due = {}
		_check(st)
		main._prof("places_check", t1)
	elif not _layout_due.is_empty() and frame > _layout_frame:
		var t1 := Time.get_ticks_usec()
		var st := _layout_due
		_layout_due = {}
		_layout(st)
		main._prof("places_layout", t1)
		laid_out = true
	# The jobs start on the frame after the layout.
	if (not _jobs.is_empty() or _chunks_dirty) and not laid_out:
		_work()
	if not _pending.is_empty():
		_upload()
	if _chunks.is_empty():
		return
	var t0 := Time.get_ticks_usec()
	var now := Time.get_ticks_msec()
	if now - _scan_ms >= 250:
		_scan_ms = now
		_assign_bands(false)
	main._prof("places", t0)


# Every chunk is in the LOD1 buffers and the chunks near the camera are also
# in the LOD0 buffers; the shader shows each instance at LOD0 or LOD1 by its
# own distance (lod_near, lod_far), so as the camera moves only the small near
# buffers change. A chunk joins them inside NEAR_IN of its band's edge and
# leaves beyond NEAR_OUT. After a layout the buffers are uploaded a few
# a frame (_upload), so no frame takes long: a long frame lets the GPU slow
# its clock, and every frame after pays for it.
func _assign_bands(force: bool) -> void:
	var cam: Camera3D = main.region_view.camera
	if cam == null:
		return
	if force:
		_by_key.clear()
		var ids := {}
		for ch in _chunks:
			ids[ch["id"]] = true
			for k in ch["items"]:
				if not _by_key.has(k):
					_by_key[k] = []
				(_by_key[k] as Array).append(ch)
		for id in _near.keys():
			if not ids.has(id):
				_near.erase(id)
	var cp := cam.global_position
	var changed := force
	for ch in _chunks:
		var d := cp.distance_to(ch["centre"]) * _planet_km
		var edge: float = (ROAD_BANDS if ch["road"] else BANDS)[0]
		var id: int = ch["id"]
		if _near.has(id):
			if d > edge * NEAR_OUT:
				_near.erase(id)
				changed = true
		elif d < edge * NEAR_IN:
			_near[id] = true
			changed = true
	if not changed:
		return
	var near := {}
	for ch in _chunks:
		if _near.has(ch["id"]):
			var items: Dictionary = ch["items"]
			for k in items:
				if not near.has(k):
					near[k] = []
				(near[k] as Array).append(ch)
	_near_by_key = near
	# After a layout every buffer is queued, the near ones first; as the camera
	# moves only the near buffers change, and they are filled at once.
	if force:
		_pending.clear()
		for lod in ["LOD0", "LOD1"]:
			for mk in _mmi:
				if (mk as String).ends_with(lod):
					_pending.append(mk)
		return
	for mk in _mmi:
		if (mk as String).ends_with("LOD0"):
			_fill(mk, near.get((mk as String).trim_suffix("/LOD0"), []))


# Uploads the pending buffers for up to UPLOAD_US a frame.
func _upload() -> void:
	var t0 := Time.get_ticks_usec()
	while not _pending.is_empty() and Time.get_ticks_usec() - t0 < UPLOAD_US:
		var mk: String = _pending.pop_front()
		var by: Dictionary = _near_by_key if mk.ends_with("LOD0") else _by_key
		_fill(mk, by.get(mk.substr(0, mk.length() - 5), []))
	main._prof("places_upload", t0)


# Fills one mesh's buffer from chunks (unless it already holds just those).
func _fill(mk: String, chunks: Array) -> void:
	var mm: MultiMesh = (_mmi[mk] as MultiMeshInstance3D).multimesh
	var k := mk.substr(0, mk.length() - 5)
	var ids := PackedInt32Array()
	for ch in chunks:
		ids.append(ch["id"])
	var sig := str(hash(ids)) + ":" + str(ids.size())
	if sig == _mk_sig.get(mk, "-"):
		return
	_mk_sig[mk] = sig
	var b := PackedFloat32Array()  # (packed arrays copy on access: join into a local)
	for ch in chunks:
		b.append_array((ch["items"] as Dictionary)[k])
	var count := b.size() / 16
	instances_drawn += count - mm.instance_count
	if mm.instance_count != count:
		mm.instance_count = count
	if count > 0:
		mm.buffer = b


# Each node's distance band in world units (the shader's lod_near, lod_far).
func _set_ranges() -> void:
	for mk in _mmi:
		var b: Array = ROAD_BANDS if (mk as String).begins_with("ways/") else BANDS
		var lod0 := (mk as String).ends_with("LOD0")
		var inst: MultiMeshInstance3D = _mmi[mk]
		inst.set_instance_shader_parameter("lod_near", 0.0 if lod0 else b[0] / _planet_km)
		inst.set_instance_shader_parameter("lod_far", (b[0] if lod0 else b[1]) / _planet_km)
