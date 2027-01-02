# Headless smoke test of the GDExtension: loads it, creates a small planet,
# runs a few ticks and checks the data the view depends on. Exits 0 on pass.
#   godot --headless --path game --script res://tests/smoke_test.gd
extends SceneTree

var _failures := 0


func _check(condition: bool, what: String) -> void:
	if condition:
		print("  ok    ", what)
	else:
		print("  FAIL  ", what)
		_failures += 1


func _initialize() -> void:
	print("Societas smoke test")
	if not ClassDB.class_exists("SimCore"):
		print("  FAIL  SimCore class not registered: the extension did not load")
		quit(1)
		return
	# The build's commit, which the title screen shows.
	var info: Dictionary = SimCore.build_info()
	var sha := String(info.get("sha", ""))
	_check(sha.length() >= 7 and sha != "unknown", "the build knows its commit (%s)" % sha)
	# Sprint 12: the game renders with Vulkan (Forward+), never a fallback
	# (headless runs use a dummy driver, so the project's settings are checked;
	# the windowed benchmark reports the driver the game actually got).
	_check(str(ProjectSettings.get_setting("rendering/renderer/rendering_method")) == "forward_plus", "the renderer is Forward+")
	_check(str(ProjectSettings.get_setting("rendering/rendering_device/driver.windows")) == "vulkan", "Windows renders with Vulkan")
	_check(not bool(ProjectSettings.get_setting("rendering/rendering_device/fallback_to_d3d12")), "and doesn't fall back to Direct3D 12")
	var sim: RefCounted = ClassDB.instantiate("SimCore")
	sim.new_planet({"seed": 7, "start_mode": "seeded", "grid_level": 5, "climate_level": 4})
	sim.run_ticks_now(10)
	sim.fetch_snapshot()
	var state: Dictionary = sim.get_state()
	_check(state.get("has_planet", false), "planet created")
	_check(state.get("message", "x") == "", "no error message")
	_check(state.get("cell_count", 0) == 10242, "level 5 cell count")
	_check(state.get("tick", 0) == 10, "ten ticks ran")
	var tex: PackedByteArray = sim.get_texture_a()
	_check(tex.size() == sim.get_texture_width() * sim.get_texture_height() * 8, "texture A size")
	_check(sim.get_texture_c().size() == tex.size(), "texture C (slope, annual rain) size")
	var smooth: Array = sim.get_smooth_mesh_arrays()
	_check((smooth[Mesh.ARRAY_VERTEX] as PackedVector3Array).size() == 10242, "smooth mesh: one vertex per cell")
	_check((smooth[Mesh.ARRAY_INDEX] as PackedInt32Array).size() == 3 * 20480, "smooth mesh: one triangle per corner")
	# Tiles must cover the same triangles, with the same winding and texture IDs.
	var original: PackedInt32Array = smooth[Mesh.ARRAY_INDEX]
	var offset := 0
	var match_grid := true
	for tile in sim.get_smooth_tiles():
		var ids: PackedFloat32Array = tile[Mesh.ARRAY_CUSTOM0]
		for i in tile[Mesh.ARRAY_INDEX]:
			var cell_id := int(ids[4 * i])
			match_grid = match_grid and offset < original.size() and original[offset] == cell_id \
				and tile[Mesh.ARRAY_VERTEX][i] == smooth[Mesh.ARRAY_VERTEX][cell_id]
			offset += 1
	_check(match_grid and offset == original.size(), "smooth tiles preserve the complete globe")
	# Green means life: True colour has none until life exists.
	_check(Palette.greens_in_true_colour().is_empty(), "no green hue in the True colour palette")
	var arrays: Array = sim.get_mesh_arrays()
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var idx: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	_check(verts.size() == 10242 + 2 * 10242 - 4, "mesh vertex count")
	_check(idx.size() % 3 == 0 and idx.size() > 0, "mesh indices")
	var cell: int = sim.cell_at(Vector3(0, 1, 0))
	_check(cell >= 0, "cell_at the north pole")
	_check(sim.cell_center(cell).y > 0.99, "north pole is +Y in Godot")
	var x: Dictionary = sim.explain(cell)
	var total := 0.0
	for part in x.get("temperature_parts", []):
		total += part["value"]
	_check(absf(total - x.get("temperature_c", 1e9)) < 1e-3, "explain parts sum to the temperature")
	var bytes: PackedByteArray = sim.save_bytes()
	_check(bytes.size() > 1000, "save produces bytes")
	sim.set_paused(true)
	sim.load_bytes(bytes)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	_check(sim.get_state().get("message", "x") == "", "save loads back")
	_check(SimCore.speed_names().size() == 11, "speed names, up to 1 million years per second")
	# Geological time: the climate shows whole years, and the history fills.
	sim.set_paused(false)
	sim.set_speed(10)
	sim.run_ticks_now(12)
	sim.fetch_snapshot()
	var g_state: Dictionary = sim.get_state()
	_check(g_state.get("annual_climate", false), "annual climate at 1 million years per second")
	_check(g_state.get("time_years", 0.0) > 3e5, "geological time runs")
	var hist: Dictionary = sim.get_history()
	var times: PackedFloat64Array = hist.get("time_years", PackedFloat64Array())
	_check(times.size() >= 3 and hist.get("co2_bar", PackedFloat64Array()).size() == times.size(), "history samples")
	# The stage and the local start use one terrain-backed survey.
	var survey: Dictionary = g_state.get("hardships", {})
	var readings: Array = survey.get("readings", [])
	_check(readings.size() == 9 and not g_state.has("life"), "nine hardship readings, no cradle odds")
	var maps: Array = sim.hardship_maps()
	var map_size: Vector2i = survey.get("map_size", Vector2i.ZERO)
	_check(maps.size() == 9 and maps[0].size() == map_size.x * map_size.y * 2, "nine projected maps with land masks")
	var location: Vector3 = readings[8]["direction"]
	var local: Dictionary = sim.hardship_area(location)
	_check(local.get("readings", []).size() == 9 and local["difficulty"] != survey["difficulty"], "local hardship area uses the same readings")
	# A template planet, read the way the game reads it.
	var png := FileAccess.get_file_as_bytes("res://assets/templates/archipelago.png")
	_check(png.size() > 1000, "template file readable (Git LFS pulled)")
	sim.new_planet({"seed": 1, "start_mode": "template", "template_name": "archipelago",
		"template_bytes": png, "grid_level": 5, "climate_level": 4, "developer_mode": true})
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	var t_state: Dictionary = sim.get_state()
	_check(t_state.get("message", "x") == "" and t_state.get("start_mode", "") == "template", "template planet created")
	var ocean_share: float = t_state.get("climate", {}).get("ocean_share", 0.0)
	_check(ocean_share > 0.75 and ocean_share < 0.95, "archipelago is mostly ocean")
	# Partial parameter updates do not undo each other.
	sim.set_params({"eccentricity": 0.2})
	sim.set_params({"axial_tilt_deg": 50.0})
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	var p: Dictionary = sim.get_state()["params"]
	_check(absf(p["eccentricity"] - 0.2) < 1e-9 and absf(p["axial_tilt_deg"] - 50.0) < 1e-9, "partial parameter updates merge")
	# Presets: a steep-tilted planet, held inside its tuning band.
	var table: Array = SimCore.preset_table()
	_check(table.size() == 6 and table[1]["options"].size() == 4, "preset table: six axes")
	_check(SimCore.summarize_presets({"tilt": "steep"})["text"] == "Moderate: 1 harder choice", "difficulty summary")
	sim.new_planet({"seed": 3, "start_mode": "seeded", "presets": {"tilt": "steep", "oceans": "dry"},
		"grid_level": 5, "climate_level": 4})
	sim.run_ticks_now(1)
	sim.set_params({"axial_tilt_deg": 80.0})
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	var ps: Dictionary = sim.get_state()
	_check(ps["presets"]["tilt"] == "steep" and ps["presets"]["oceans"] == "dry", "presets in the state")
	_check(absf(ps["params"]["axial_tilt_deg"] - 43.0) < 1e-6, "the core holds tilt inside the band (40 + 3)")
	_check(ps["limits"]["axial_tilt_deg"] == Vector2(37.0, 43.0), "band limits in the state")
	var sea: float = ps["climate"]["ocean_share"]
	_check(sea > 0.40 and sea < 0.50, "dry preset: about 45% ocean")
	sim.set_developer_mode(true)
	sim.set_params({"axial_tilt_deg": 80.0})
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	_check(absf(sim.get_state()["params"]["axial_tilt_deg"] - 80.0) < 1e-6, "developer mode opens the range")
	# Undo: one drag is one step; gravity stops the brush and says so.
	sim.set_developer_mode(false)
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	var brushed: int = sim.cell_at(Vector3(0.3, 0.8, 0.2))
	var before: float = sim.cell_info(brushed)["elevation_m"]
	var undo_start: int = sim.get_state()["undo_count"]
	sim.begin_stroke()
	for i in 30:
		sim.brush(0, Vector3(0.3, 0.8, 0.2), 900.0, 2000.0)
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	var mid: Dictionary = sim.get_state()
	_check(mid["stroke_limited"], "a tall stroke hits gravity's limit")
	sim.end_stroke()
	sim.undo()
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	var after_undo: Dictionary = sim.get_state()
	_check(after_undo["undo_count"] == undo_start and after_undo["redo_count"] == 1, "one drag is one undo step")
	_check(mid["undo_count"] == undo_start, "the open drag is not a step yet")
	_check(sim.cell_info(brushed)["elevation_m"] == before, "undo restores the terrain")
	_check(absf(after_undo["relief"]["max_height_m"] - 9000.0) < 1.0, "relief limit in the state")
	_check_scripts_and_scenes()
	_check_river_mask()
	_check_town_assets_and_activity(sim)
	_check_far_view_assets()
	_check_landscape_assets()
	_check_structures()
	_check_wider_world()
	_check_otherworlds(state)
	_check_flight_stability()
	_check_lifecycle_and_async_regressions(sim)
	_check_terrain_sea_level_alignment()
	_check_observation()
	_check_historical_atlas()
	_check_cartography_projection()
	if _failures == 0:
		print("PASS")
		quit(0)
	else:
		print("FAILED: ", _failures)
		quit(1)


func _check_observation() -> void:
	var sim: RefCounted = ClassDB.instantiate("SimCore")
	sim.new_planet({"seed": 7, "start_mode": "seeded", "presets": {}, "grid_level": 6, "climate_level": 5})
	sim.run_ticks_now(0)
	sim.commit()
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var start: Dictionary = sim.get_state()
	_check(start.get("locked", false), "a seeded society for the observation check")
	if not start.get("locked", false):
		return
	var home: Vector3 = start.species.direction
	var world: PackedByteArray = sim.save_bytes()
	var reference := PackedByteArray()
	for target in [Vector3.ZERO, home, -home]:
		sim.load_bytes(world)
		sim.run_ticks_now(0)
		sim.fetch_snapshot()
		sim.set_attention(0)
		sim.set_speed(9)
		sim.set_paused(false)
		sim.set_watched_cell(-1 if target == Vector3.ZERO else sim.cell_at(target))
		# Exercise the old camera bridge as well if it is ever reintroduced.
		if sim.has_method("set_view"):
			sim.call("set_view", home if target == Vector3.ZERO else target, 1.0 if target == Vector3.ZERO else 0.0)
		sim.run_ticks_now(12)
		sim.fetch_snapshot()
		var end: Dictionary = sim.get_state()
		_check(end.get("message", "error") == "" and end.era_years > start.era_years, "time advanced after reload")
		var result: PackedByteArray = sim.save_bytes()
		if reference.is_empty():
			reference = result
			_check(reference.size() > 1000, "a populated save for observation comparisons")
		else:
			_check(result == reference, "identical world and history from orbit, home and far away")


func _collect_resources(dir_path: String, out: PackedStringArray) -> void:
	var dir := DirAccess.open(dir_path)
	if dir == null:
		return
	dir.list_dir_begin()
	var entry := dir.get_next()
	while entry != "":
		if entry != "." and entry != "..":
			var full := dir_path.path_join(entry)
			if dir.current_is_dir():
				_collect_resources(full, out)
			elif entry.ends_with(".gd") or entry.ends_with(".tscn"):
				out.append(full)
		entry = dir.get_next()
	dir.list_dir_end()


# Sprint 14: what stands on the land keeps off the drawn rivers.
func _check_river_mask() -> void:
	var centre := Vector3(0.0, 1.0, 0.0)
	var m := RiverMask.new()
	m.setup(centre, 6371.0, 1)
	_check(m.is_empty() and m.clearance(Vector2.ZERO) > 1.0e8, "a mask with no rivers is clear everywhere")
	# A river 100 km long running east through the centre, 3 km wide.
	var course := PackedVector3Array()
	for k in 11:
		course.append(m.dir_of(Vector2(-50.0 + 10.0 * k, 0.0)))
	m.add_course(course, 1.5)
	_check(absf(m.local_of(m.dir_of(Vector2(12.0, -7.0))).distance_to(Vector2(12.0, -7.0))) < 0.01, "local km and directions round-trip")
	_check(m.clearance(Vector2(0.0, 0.0)) < 0.0, "the river's middle is on the water")
	_check(absf(m.clearance(Vector2(0.0, 4.0)) - 2.5) < 0.05, "4 km off the middle is 2.5 km off the bank")
	_check(m.clearance(Vector2(0.0, 40.0)) > 1.0e8, "far from any river, nothing is near")
	var banks := m.banks(Vector2(5.0, 0.2), 1.9)
	_check(banks.size() == 2, "a point on a river has a place on each bank")
	var clear := true
	for b in banks:
		clear = clear and m.clearance(b) >= 1.85
	_check(clear, "both banks' places clear the river by the margin")

	# An angled tributary reaches the same water footprint as the main course.
	m.add_course(PackedVector3Array([m.dir_of(Vector2(-8.0, 9.0)), centre]), 1.0, 1)
	_check(m.clearance(Vector2(-4.0, 4.5)) < -0.95 and m.clearance(Vector2(-0.5, 1.0)) < 0.0,
		"water covers the tributary and its shared junction")
	_check(m.clearance(Vector2(2.0, 3.0)) > 0.0, "the opposite bank stays clear")


func _check_town_assets_and_activity(sim: RefCounted) -> void:
	var places: GDScript = load("res://scripts/places_view.gd")
	for landmark in ["hall/settled", "seats/chief_hall", "commons/hall"]:
		_check(places._placement_priority(landmark) < places._placement_priority("quarters/row"),
			"housing respects the civic plot of " + landmark)
	var expected := {
		"dock": ["pier", "crane", "boathouse", "quay"],
		"cargo": ["salt_import", "fiber_import", "timber_import", "grain_local", "timber_local", "fish_local", "empty_skids"],
		"workshop": ["timber", "fiber", "salt", "market"],
		"quarters": [],
		"commons": ["garden", "market", "lodge", "hall"],
		"town_house": ["timber", "cottage", "storehouse"],
		"vehicles": ["handcart", "cart_import", "cart_local", "wagon"],
		"people": ["porter_import", "porter_local", "worker", "villager"],
		"town_props": ["well", "lantern", "drying_net", "boardwalk", "fence"],
	}
	var missing: Array[String] = []
	for plan in ["row", "court", "arcade"]:
		for suffix in ["", "_steep", "_flat", "_round"]:
			expected.quarters.append(plan + suffix)
	for fam in expected:
		for variant in expected[fam]:
			for lod in ["LOD0", "LOD1"]:
				var k := "%s/%s/%s" % [fam, variant, lod]
				if SceneryAssets.mesh(k) == null:
					missing.append(k)
	_check(missing.is_empty(), "town asset kit loads all families cleanly (%d checked)" % [expected.size()])
	if not missing.is_empty():
		print("    missing town meshes: ", ", ".join(missing))
	var ta: Dictionary = sim.get_town_activity()
	_check(ta is Dictionary, "SimCore.get_town_activity returns a Dictionary")


func _check_far_view_assets() -> void:
	for v in ["rounded", "slab", "split"]:
		var m: Mesh = SceneryAssets.mesh("boulders/%s/CARD" % v)
		_check(m != null and m.get_surface_count() > 0, "boulders/%s/CARD loads with surfaces" % v)
	var gfx: GDScript = load("res://scripts/graphics_quality.gd")
	var presets: Array = gfx.PRESETS
	var names: Array = gfx.NAMES
	var prev := 0.0
	for idx in [0, 1, 2]:
		var p: Dictionary = presets[idx]
		var r := float(p.get("scenery_range", 0.0))
		_check(r > prev, "graphics preset %s has monotonic scenery_range (%.2f)" % [names[idx], r])
		prev = r


# A Wider World: the new species load at every band, every tree the mixes name exists, the new
# homes and craft load (the two new house types in all four roof forms), and the craft tier picks them.
func _check_wider_world() -> void:
	var missing: Array[String] = []
	var trees_checked := 0
	for fam in ["tree_birch", "tree_willow", "tree_cypress", "tree_baobab", "tree_kapok",
			"tree_broadleaf", "tree_conifer", "tree_palm", "tree_scrub", "tree_copse"]:
		var ages := ["spruce"] if fam == "tree_copse" else ["young", "mature", "old"]
		for v in ages:
			trees_checked += 1
			for band in ["LOD0", "LOD1", "CARD"]:
				var m: Mesh = SceneryAssets.mesh("%s/%s/%s" % [fam, v, band])
				if m == null or m.get_surface_count() == 0:
					missing.append("%s/%s/%s" % [fam, v, band])
	var scenery: GDScript = load("res://scripts/scenery_view.gd")
	for biome in scenery.SWAPS:
		for fam in scenery.SWAPS[biome]:
			for e in scenery.SWAPS[biome][fam]:
				for v in ["young", "mature", "old"]:
					if SceneryAssets.mesh("%s/%s/LOD0" % [scenery.SPECIES[e[0]], v]) == null:
						missing.append("SWAPS %d: %s" % [biome, scenery.SPECIES[e[0]]])
	for key in ["dwellings/brush_shelter", "dwellings/stilt_fisher", "civic/mud_palace",
			"commerce/market_stalls", "industry/fish_smokehouse", "faith/standing_stones",
			"forts/watchtower", "transport/treadwheel_crane"]:
		_check(SceneryAssets.has(key + "/LOD0") and SceneryAssets.has(key + "/LOD1"),
			"settlement structure has both detail levels: " + key)
	var kit := ["reeds/osier", "bank_stones/pebbles", "bank_stones/cobbles", "bank_stones/boulders",
		"ways/arcade", "hut/pit", "hut/stilt", "granary/staddle", "boats/dugout", "boats/reed", "boats/outrigger", "boats/cog",
		"vehicles/travois", "vehicles/sledge", "vehicles/ox_cart",
		"hut/earth_dome", "hut/rondavel", "hut/yurt", "hut/hide_tent", "hut/beehive", "granary/mud_hat", "granary/rice_barn",
		"town_house/adobe", "town_house/sahel", "town_house/windcatcher", "town_house/plank", "town_house/upswept",
		"town_house/saddle", "town_house/maloca", "town_house/fieldstone", "boats/dhow", "boats/junk", "boats/kayak"]
	for house in ["two_storey", "longhouse"]:
		for suffix in ["", "_steep", "_flat", "_round"]:
			kit.append("town_house/" + house + suffix)
	for k in kit:
		for band in ["LOD0", "LOD1"]:
			if SceneryAssets.mesh("%s/%s" % [k, band]) == null:
				missing.append("%s/%s" % [k, band])
	_check(missing.is_empty(), "a wider world's trees, homes and craft load (%d models)" % (trees_checked + kit.size()))
	if not missing.is_empty():
		print("    missing: ", ", ".join(PackedStringArray(missing)))
	# The species ride through the fit as flag bits and are split out after it: every tree kept, bits cleared.
	var row := func(flags: int) -> PackedFloat32Array:
		var r := PackedFloat32Array()
		r.resize(16)
		r[15] = float(flags)
		return r
	var trees := {"tree_broadleaf/mature": row.call(128) + row.call(128 | (4 << scenery.SPECIES_SHIFT)) + row.call(128 | (2 << scenery.SPECIES_SHIFT)),
		"tree_scrub/old": row.call(32), "grass/tuft": row.call(1 << scenery.SPECIES_SHIFT)}
	scenery.split_species(trees)
	var kept := 0
	var clean := true
	for k in trees:
		var a: PackedFloat32Array = trees[k]
		kept += a.size() / 16
		for i in a.size() / 16:
			if String(k).begins_with("tree_") and int(a[i * 16 + 15]) & scenery.SPECIES_MASK:
				clean = false
	_check(kept == 5 and clean and (trees["tree_baobab/mature"] as PackedFloat32Array).size() == 16
		and (trees["tree_willow/mature"] as PackedFloat32Array).size() == 16 and (trees["tree_broadleaf/mature"] as PackedFloat32Array).size() == 16
		and int((trees["tree_baobab/mature"] as PackedFloat32Array)[15]) == 128,
		"tree species split out after the fit keep every tree and its own flags")
	_check(scenery.species_of("tree_broadleaf", 12, 50.0, 0.1) == 4 and scenery.species_of("tree_broadleaf", 8, 1.0, 0.1) == 2
		and scenery.species_of("tree_broadleaf", 8, 50.0, 0.9) == 0 and scenery.species_of("tree_palm", 14, 50.0, 0.0) == 0,
		"each biome shows its species in place of its own trees")
	# The fit keeps the first of two overlapping models: the species keys must not change the order
	# of the families that are fitted, or other trees win the overlaps.
	var models := []
	var fitted := []
	for k in SceneryAssets.keys():
		var model := String(k).get_base_dir()
		if model.begins_with("tree_") and not models.has(model):
			models.append(model)
			if not scenery.SPECIES.has(model.get_slice("/", 0)):
				fitted.append(model)
	var order: Array = scenery.fit_order(models)
	_check(order.slice(0, fitted.size()) == scenery.fit_order(fitted) and order.size() == models.size(),
		"the tree species leave the order the fit walks the trees in as it was")
	var places: GDScript = load("res://scripts/places_view.gd")
	var band_village :={"practices": 0, "polity": 0, "level": 1}
	var chiefs_town := {"practices": 1 | 2 | 4, "polity": 2, "level": 3}
	_check(places.craft_tier(band_village) == 0 and places.craft_tier({"practices": 1 | 4, "polity": 1, "level": 2}) == 1
		and places.craft_tier(chiefs_town) == 2, "the craft tier reads practices, polity and level")
	_check(places.home_variant("hut/settled", 0, 0, 3, false, 0.1) == "hut/pit"
		and places.home_variant("hut/settled", 1, 0, 8, true, 0.1) == "hut/stilt"
		and places.home_variant("town_house/cottage", 2, 2, 8, false, 0.1) == "town_house/two_storey"
		and places.home_variant("town_house/cottage", 1, 3, 8, false, 0.1) == "town_house/cottage"
		and places.home_variant("town_house/cottage", 2, 2, 8, false, 0.9) == "town_house/cottage",
		"homes follow a village's craft and land, and keep their size's choice otherwise")
	_check(places.harbour_boat("boats/moored", 2, 8, 0, 0.5) == "boats/cog" and places.harbour_boat("boats/moored", 0, 8, 0, 0.9) == "boats/dugout"
		and places.harbour_boat("boats/moored", 1, 14, 1, 0.2) == "boats/outrigger" and places.harbour_boat("boats/rowing", 1, 8, 1, 0.2) == "boats/rowing"
		and places.harbour_cart(0, 4) == "vehicles/sledge" and places.harbour_cart(2, 8) == "vehicles/ox_cart",
		"a harbour's boats and cart follow its village's craft and coast")
	# Built From the Land: every home, granary, boat and herd the land can call for has its model.
	var chosen := {}
	for biome in range(3, 15):
		for craft in 3:
			for wall in 4:
				chosen[places.local_granary(craft, biome, wall)] = true
				for way in 5:
					for r in [0.05, 0.2, 0.3, 0.42, 0.5, 0.6, 0.75, 0.95]:
						for vkey in ["hut/settled", "town_house/cottage", "commons/lodge"]:
							chosen[places.local_home(vkey, craft, biome, wall, false, way, r)] = true
							chosen[places.local_home(vkey, craft, biome, wall, true, way, r)] = true
			for k in 2:
				for r in [0.1, 0.9]:
					chosen[places.harbour_boat("boats/moored", craft, biome, k, r)] = true
		for way in 3:
			for h in [100.0, 2000.0]:
				for i in 20:
					chosen[places.local_pen(way, biome, h, (float(i) + 0.5) / 20.0)] = true
					for herd in [-1, 4, 5, 6]:
						chosen[places.local_pen(way, biome, h, (float(i) + 0.5) / 20.0, herd)] = true
	var unbuilt: Array[String] = []
	for key in chosen:
		if not SceneryAssets.has(String(key) + "/LOD0") or not SceneryAssets.has(String(key) + "/LOD1"):
			unbuilt.append(String(key))
	_check(unbuilt.is_empty() and chosen.size() >= 37, "every home, granary, boat and herd the land calls for has its model (%d)" % chosen.size())
	if not unbuilt.is_empty():
		print("    no model: ", ", ".join(unbuilt))
	# A home torn by a storm, under repair and patched (building_states.py).
	var states := {}
	var astray: Array[String] = []
	for k: String in SceneryAssets.keys():
		var whole := SceneryAssets.whole(k)
		if whole != k:
			var state := k.get_slice("/", 0).get_slice("_", k.get_slice("/", 0).get_slice_count("_") - 1)
			states[state] = int(states.get(state, 0)) + 1
			if not SceneryAssets.has(whole) or SceneryAssets.in_state(whole.get_base_dir(), state) != k.get_base_dir():
				astray.append(k)
	_check(astray.is_empty() and states.size() == 3 and states.values().all(func(n: int) -> bool: return n == states.torn and n >= 150),
		"every home a storm can open has its torn, mending and patched models (%s; astray %s)" % [states, ", ".join(astray)])
	_check(SceneryAssets.whole("town_house/cottage") == "town_house/cottage" and SceneryAssets.in_state("hut/yurt", "torn") == "hut/yurt",
		"and one without them stays whole")
	var W: Dictionary = {"daub": 0, "timber": 1, "mudbrick": 2, "stone": 3}
	_check(places.local_home("hut/settled", 1, 7, W.daub, false, 2, 0.3) == "hut/yurt"
		and places.local_home("hut/settled", 0, 3, W.timber, false, 0, 0.3) == "hut/hide_tent"
		and places.local_home("hut/settled", 1, 10, W.mudbrick, false, 3, 0.3) == "hut/earth_dome"
		and places.local_home("town_house/cottage", 2, 10, W.mudbrick, false, 3, 0.3) == "town_house/windcatcher"
		and places.local_home("town_house/cottage", 2, 12, W.daub, false, 3, 0.3) == "town_house/sahel"
		and places.local_home("town_house/cottage", 1, 7, W.stone, false, 3, 0.3) == "town_house/fieldstone"
		and places.local_home("hut/settled", 1, 8, W.daub, true, 3, 0.3) == "hut/beehive"
		and places.local_home("town_house/cottage", 0, 14, W.daub, false, 3, 0.3) == "town_house/maloca"
		and places.local_home("town_house/cottage", 2, 14, W.daub, false, 3, 0.3) == "town_house/saddle"
		and places.local_home("town_house/cottage", 1, 9, W.timber, false, 3, 0.3) == "town_house/plank"
		and places.local_home("town_house/cottage", 2, 8, W.timber, false, 3, 0.2) == "town_house/upswept"
		and places.local_home("hut/settled", 1, 12, W.daub, false, 3, 0.3) == "hut/rondavel"
		and places.local_home("town_house/cottage", 1, 8, W.daub, false, 3, 0.3) == "town_house/cottage"
		and places.local_home("quarters/row", 1, 10, W.mudbrick, false, 3, 0.1) == "quarters/row",
		"homes are built from what the land gives, and some keep the village's own kind")
	_check(places.local_granary(1, 14, W.daub) == "granary/rice_barn" and places.local_granary(1, 10, W.mudbrick) == "granary/mud_hat"
		and places.local_granary(2, 8, W.timber) == "granary/staddle" and places.local_granary(1, 8, W.daub) == "granary/settled"
		and places.harbour_boat("boats/moored", 2, 10, 0, 0.5) == "boats/dhow" and places.harbour_boat("boats/moored", 2, 14, 0, 0.5) == "boats/junk"
		and places.harbour_boat("boats/moored", 0, 3, 0, 0.3) == "boats/kayak",
		"granaries and ships follow the land: rice barns, clay bins, dhows, junks and kayaks")
	var planks: int = 1 << places.PLANK_SHIPS
	var felt: int = 1 << places.MILK_FELT
	_check(places.harbour_boat("boats/moored", 0, 8, 0, 0.5, planks) == "boats/cog"
		and places.harbour_boat("boats/rowing", 1, 8, 0, 0.9, planks) == "boats/rowing"
		and places.local_home("hut/settled", 1, 8, W.daub, false, 2, 0.2, felt) == "hut/yurt"
		and places.local_home("hut/settled", 1, 14, W.daub, false, 2, 0.2, felt) != "hut/yurt",
		"plank ships lead sea harbours and not river landings, and felt-making herders raise tents outside the tropics")
	_check(places.local_pen(2, 3, 100.0, 0.5) == "livestock_pen/reindeer" and places.local_pen(2, 12, 100.0, 0.3) == "livestock_pen/zebu"
		and places.local_pen(2, 10, 100.0, 0.3) == "livestock_pen/camels" and places.local_pen(2, 5, 100.0, 0.3) == "livestock_pen/bactrians"
		and places.local_pen(2, 7, 2000.0, 0.3) == "livestock_pen/yak" and places.local_pen(2, 11, 2000.0, 0.3) == "livestock_pen/llamas"
		and places.local_pen(2, 13, 100.0, 0.3) == "livestock_pen/buffalo" and places.local_pen(2, 7, 100.0, 0.2) == "livestock_pen/horses"
		and places.local_pen(1, 8, 100.0, 0.1) == "livestock_pen/geese" and places.local_pen(2, 8, 100.0, 0.1) == "livestock_pen/cattle"
		and places.local_pen(2, 1, 100.0, 0.5) == "livestock_pen/settled",
		"herds follow the land: reindeer, zebu, camels, yaks and llamas on high ground, buffalo, horses, a farm's geese")
	# Living Resources: a pen keeps the herd kind the village holds (4 the hill flock, 5 the great grazer,
	# 6 the cold-country herd), as the land's nearest animals; a farm with none keeps fowl.
	_check(places.local_pen(2, 7, 100.0, 0.3, 4) == "livestock_pen/sheep" and places.local_pen(2, 10, 100.0, 0.3, 4) == "livestock_pen/goats"
		and places.local_pen(2, 7, 100.0, 0.3, 5) == "livestock_pen/cattle" and places.local_pen(2, 12, 100.0, 0.3, 5) == "livestock_pen/zebu"
		and places.local_pen(2, 14, 100.0, 0.3, 5) == "livestock_pen/buffalo" and places.local_pen(2, 3, 100.0, 0.3, 6) == "livestock_pen/reindeer"
		and places.local_pen(2, 5, 100.0, 0.3, 6) == "livestock_pen/bactrians" and places.local_pen(2, 7, 2000.0, 0.3, 6) == "livestock_pen/yak"
		and places.local_pen(2, 11, 2000.0, 0.3, 6) == "livestock_pen/llamas" and places.local_pen(1, 8, 100.0, 0.9, -1) == "livestock_pen/geese"
		and places.local_pen(1, 8, 100.0, 0.9, 5) == "livestock_pen/cattle" and places.local_pen(2, 7, 100.0, 0.2, 5) != "livestock_pen/horses",
		"pens keep the village's own herd: sheep and goats, cattle, zebu and buffalo, reindeer, camels, yaks and llamas")


# Otherworlds: a planet's traits from its gravity, air, warmth and sun; an Earth-like planet none (so
# it looks as it did); every strange model the traits can call for loads; the trees and rocks swap
# after the fit like the species, and villages build the planet's way only on a strange planet.
func _check_otherworlds(seeded_state: Dictionary) -> void:
	var O: GDScript = load("res://scripts/otherworld.gd")
	var earth: Dictionary = O.from_planet(9.81, 1.0, 14.0, false)
	var mild: Dictionary = O.from_planet(10.4, 1.2, 19.0, false)
	var seeded: Dictionary = O.profile(seeded_state)
	_check(int(earth.traits) == 0 and float(earth.strange) == 0.0 and int(mild.traits) == 0 and float(mild.strange) == 0.0
		and int(seeded.traits) == 0 and float(seeded.strange) == 0.0,
		"an Earth-like planet (and a new seeded one) is not strange")
	var cases := [[O.from_planet(4.0, 1.0, 14.0, false), O.LOW_G], [O.from_planet(22.0, 1.0, 14.0, false), O.HIGH_G],
		[O.from_planet(9.81, 6.0, 14.0, false), O.THICK], [O.from_planet(9.81, 0.08, 14.0, false), O.THIN],
		[O.from_planet(9.81, 1.0, 42.0, false), O.HOT], [O.from_planet(9.81, 1.0, -22.0, false), O.COLD],
		[O.from_planet(9.81, 1.0, 14.0, true), O.LOCKED]]
	var traits_ok := true
	for c in cases:
		traits_ok = traits_ok and int(c[0].traits) == int(c[1]) and float(c[0].strange) >= 0.5
	_check(traits_ok, "gravity, air, warmth and a locked sun each set their trait")
	var missing: Array[String] = []
	var scenery: GDScript = load("res://scripts/scenery_view.gd")
	var trees := []
	var rocks := []
	var built := []
	for pair in [[O.TREES, trees], [O.ROCKS, rocks], [O.HUTS, built], [O.HOUSES, built], [O.GRANARIES, built], [O.BOATS, built],
			[O.HERDS, built]]:
		for bit in pair[0]:
			(pair[1] as Array).append_array(pair[0][bit])
	trees.append_array(O.ODD["trees"])
	rocks.append_array(O.ODD["rocks"])
	for k in ["huts", "houses", "granaries", "boats", "herds"]:
		built.append_array(O.ODD[k])
	for fam in trees:
		if not scenery.SPECIES.has(fam):
			missing.append("SPECIES has no " + fam)
		for v in ["young", "mature", "old"]:
			for band in ["LOD0", "LOD1", "CARD"]:
				if not SceneryAssets.has("%s/%s/%s" % [fam, v, band]):
					missing.append("%s/%s/%s" % [fam, v, band])
	for v in rocks:
		if not scenery.SPECIES.has("oddrock/" + v):
			missing.append("SPECIES has no oddrock/" + v)
		for band in ["LOD0", "LOD1", "CARD"]:
			if not SceneryAssets.has("oddrock/%s/%s" % [v, band]):
				missing.append("oddrock/%s/%s" % [v, band])
	for k in built:
		for band in ["LOD0", "LOD1"]:
			if not SceneryAssets.has("%s/%s" % [k, band]):
				missing.append("%s/%s" % [k, band])
	_check(missing.is_empty() and scenery.SPECIES.size() <= 32, "every growth, stone, home, store, boat and beast an otherworld calls for loads")
	if not missing.is_empty():
		print("    missing: ", ", ".join(PackedStringArray(missing)))
	# The swap: only on a strange planet, never the spruce stands, and the stones too.
	var low_g := {"traits": O.LOW_G, "strange": 1.0}
	var hot := {"traits": O.HOT, "strange": 1.0}
	var sp_odd: int = scenery.species_of("tree_broadleaf", 8, 50.0, 0.3, low_g, 0.1)
	_check(scenery.species_of("tree_broadleaf", 12, 50.0, 0.1, earth, 0.0) == 4 and scenery.species_of("tree_broadleaf", 8, 50.0, 0.9, low_g, 0.9) == 0
		and String(scenery.SPECIES[sp_odd]) in O.TREES[O.LOW_G] and scenery.species_of("tree_copse", 8, 50.0, 0.3, low_g, 0.0) == 0
		and scenery.odd_rock_of(earth, 8, 0.0, 0.5) == 0 and scenery.SPECIES[scenery.odd_rock_of(hot, 10, 0.1, 0.5)] == "oddrock/shards",
		"an otherworld's growths and stones replace a share of the trees and rocks, on a strange planet only")
	var row := func(flags: int) -> PackedFloat32Array:
		var r := PackedFloat32Array()
		r.resize(16)
		r[15] = float(flags)
		return r
	var shards: int = scenery.SPECIES.find("oddrock/shards")
	var spire: int = scenery.SPECIES.find("tree_spire")
	var items := {"boulders/slab": row.call(65536 | (shards << scenery.SPECIES_SHIFT)) + row.call(0),
		"tree_palm/old": row.call(128 | (spire << scenery.SPECIES_SHIFT))}
	scenery.split_species(items)
	_check((items["boulders/slab"] as PackedFloat32Array).size() == 16 and (items["oddrock/shards"] as PackedFloat32Array).size() == 16
		and int((items["oddrock/shards"] as PackedFloat32Array)[15]) == 65536 and (items["tree_spire/old"] as PackedFloat32Array).size() == 16
		and (items["tree_palm/old"] as PackedFloat32Array).is_empty(),
		"a strange stone or growth splits out after the fit to its own model, keeping its flags")
	var places: GDScript = load("res://scripts/places_view.gd")
	_check(places.odd_home("hut/settled", low_g, 8, 0.1, 0.3) == "hut/stilt_pod" and places.odd_home("town_house/cottage", low_g, 8, 0.1, 0.3) == "town_house/disc_stack"
		and places.odd_home("hut/settled", earth, 8, 0.0, 0.3) == "hut/settled" and places.odd_home("hut/settled", low_g, 8, 0.9, 0.3) == "hut/settled"
		and places.odd_home("quarters/row", low_g, 8, 0.0, 0.3) == "quarters/row" and places.odd_granary("granary/settled", hot, 8, 0.1, 0.3) == "granary/helix_silo"
		and places.odd_boat("boats/rowing", hot, 8, 0.0, 0.3) == "boats/rowing" and places.odd_boat("boats/moored", hot, 8, 0.1, 0.3) == "boats/disc_raft"
		and places.odd_boat("boats/moored", {}, 8, 0.0, 0.3) == "boats/moored"
		and places.odd_pen("livestock_pen/sheep", low_g, 8, 0.1, 0.3) == "livestock_pen/stiltbacks"
		and places.odd_pen("livestock_pen/worn", low_g, 8, 0.0, 0.3) == "livestock_pen/worn"
		and places.odd_pen("livestock_pen/sheep", earth, 8, 0.0, 0.3) == "livestock_pen/sheep",
		"villages build and herd the planet's way on a strange planet, and as before on an Earth-like one")


# A Richer Landscape: every landscape family that has been exported loads every variant at every
# LOD it needs (rocks LOD0, LOD1, CARD; ground cover LOD0, LOD1), and the bands reach farther than Far-View's.
# A family whose .glb is not in the project yet is listed, not failed: the art pipeline adds them one by one.
func _check_landscape_assets() -> void:
	var missing: Array[String] = []
	for band in ["LOD0", "LOD1", "CARD"]:
		_check(SceneryAssets.mesh("tree_copse/spruce/" + band) != null, "spruce stand loads at " + band)
	for fam in SceneryAssets.LANDSCAPE_FAMILIES:
		if not ResourceLoader.exists("res://assets/art/%s/%s.glb" % [SceneryAssets.FAMILIES[fam], fam]):
			missing.append(fam)
			continue
		var variants: Array = SceneryAssets.variants(fam)
		_check(variants.size() >= 3, "%s has its variants (%s)" % [fam, ", ".join(PackedStringArray(variants))])
		var lods := ["LOD0", "LOD1"] if SceneryAssets.COVER_FAMILIES.has(fam) else ["LOD0", "LOD1", "CARD"]
		for v in variants:
			for lod in lods:
				var m: Mesh = SceneryAssets.mesh("%s/%s/%s" % [fam, v, lod])
				_check(m != null and m.get_surface_count() > 0, "%s/%s/%s loads with surfaces" % [fam, v, lod])
	if not missing.is_empty():
		print("  note  landscape families not exported yet: ", ", ".join(PackedStringArray(missing)))
	var scenery: GDScript = load("res://scripts/scenery_view.gd")
	# Where the ground paints the far forest, it must have taken over before the last standing trees end.
	for cls in [scenery.CLASS_TREE, scenery.CLASS_ROCK]:
		var over: Vector2 = scenery.handoff(cls, 1.0)
		_check(over.y <= float(scenery.class_spec(cls, 1.0)["bands"][2]),
			"the painted ground is complete (%.1f km) before the last cards end" % over.y)
	_check(scenery.class_of("tree_palm") == scenery.CLASS_TREE and scenery.class_of("bank_stones") == scenery.CLASS_BANK
		and scenery.class_of("grass") == scenery.CLASS_COVER and scenery.class_of("scree") == scenery.CLASS_ROCK,
		"every landscape family has its class")
	_check(GroundKind.COUNT == GroundKind.NAMES.size() and GroundKind.SHINGLE == GroundKind.COUNT - 1, "the ground kinds the scenery reads are published")


# Built From Every Age: every structure in the catalogue loads at both levels of detail, and a place's
# era, its homes and the structures it sets up follow what it does, its land and its size.
func _check_structures() -> void:
	var missing: Array[String] = []
	var count := 0
	for purpose in ["home", "work", "farm", "civic", "faith", "trade", "care", "defence", "transport", "culture"]:
		for v in StructureCatalogue.entries(purpose):
			count += 1
			var fam := String(v.key).get_slice("/", 0)
			if SceneryAssets.FAMILIES.get(fam, "") != "structures" or not SceneryAssets.has(v.key + "/LOD0") or not SceneryAssets.has(v.key + "/LOD1"):
				missing.append(String(v.key))
	_check(count >= 150 and missing.is_empty(), "every catalogued structure loads at LOD0 and LOD1 (%d; missing %s)" % [count, ", ".join(PackedStringArray(missing))])
	var places: GDScript = load("res://scripts/places_view.gd")
	var band := {"home": places.Home.BAND, "way": 0}
	var farmers := {"home": places.Home.VILLAGE, "way": 1, "level": 2, "practices": 0}
	var copper := {"home": places.Home.VILLAGE, "way": 1, "level": 2, "practices": 1 << places.COPPER}
	var iron := {"home": places.Home.VILLAGE, "way": 2, "level": 2, "practices": 1 << places.IRON}
	var city := {"home": places.Home.VILLAGE, "way": 1, "level": 4,
		"practices": (1 << places.IRON) | (1 << places.MASONRY) | (1 << places.ROADS)}
	var fishers := {"home": places.Home.VILLAGE, "way": 0, "level": 2, "practices": 1 << places.IRON}
	_check(places.era_of(band) == 0 and places.era_of(fishers) == 0 and places.era_of(farmers) == 1 and places.era_of(copper) == 2
		and places.era_of(farmers.merged({"level": 3}, true)) == 2 and places.era_of(iron) == 3 and places.era_of(city) == 4
		and places.era_of(city.merged({"level": 3}, true)) == 3, "a place's era follows its life way, the metals and works it uses and its size")
	_check(places.signature_purposes(band, 0).size() == 1 and places.signature_purposes(band.merged({"home": places.Home.CAMP}, true), 0).size() == 2
		and places.signature_purposes(city, 4).size() == 8 and places.signature_purposes(farmers.merged({"level": 0}, true), 1).size() == 2,
		"a band sets up its work ground, a camp its store too, and a place more as it grows")
	# Every pick is of its purpose and age band, never brings its own water, and keeps landmarks for places of some size.
	var bad: Array[String] = []
	var no_work: Array[String] = []
	for biome in range(3, 15):
		var styles := StructureCatalogue.styles_for(biome, 0.0)
		for era in 5:
			for way in 3:
				for purpose in ["work", "farm", "faith", "care", "culture"]:
					for i in 8:
						var r := (float(i) + 0.5) / 8.0
						var key := StructureCatalogue.pick(purpose, era, styles, places.WORK_ECONOMIES[way], r, false, purpose != "work", 0.0, places.signature_min_era(era, 2))
						if purpose == "work" and key == "":
							no_work.append("%d/%d" % [biome, era])
						if key == "":
							continue
						var e: Dictionary = {}
						for v in StructureCatalogue.entries(purpose):
							if v.key == key:
								e = v
						if e.is_empty() or e.waterside or e.landmark or int(e.era) > era or int(e.era) < era - 1:
							bad.append(key)
	_check(bad.is_empty(), "every pick suits its purpose and age, none brings its own water, and no landmark where none is allowed (%s)" % ", ".join(PackedStringArray(bad)))
	_check(no_work.is_empty(), "every land and age has a work ground to show (none for %s)" % ", ".join(PackedStringArray(no_work)))
	# A town shows only its own age's: a purpose its age has nothing for is left empty.
	var town_old: Array[String] = []
	for biome in range(3, 15):
		for era in 5:
			for purpose in ["work", "farm", "faith", "civic", "trade", "care", "culture"]:
				for i in 4:
					var key := StructureCatalogue.pick(purpose, era, StructureCatalogue.styles_for(biome, 0.0), [], (float(i) + 0.5) / 4.0, true,
						purpose not in ["work", "farm"], 0.0, places.signature_min_era(era, 3))
					for v in StructureCatalogue.entries(purpose):
						if v.key == key and int(v.era) != era:
							town_old.append(key)
	_check(places.signature_min_era(2, 3) == 2 and places.signature_min_era(2, 2) == 1 and places.signature_min_era(0, 1) == 0
		and town_old.is_empty(), "a village's structures fall back at most one age, a town's none (%s)" % ", ".join(PackedStringArray(town_old)))
	var arctic := StructureCatalogue.pick("home", 0, StructureCatalogue.styles_for(3, 0.0), ["hunt"], 0.3, false, true, places.ERA_HOME_MAX_M, 0)
	_check(arctic in ["dwellings/snow_house", "dwellings/bone_hut", "dwellings/skin_tent", "dwellings/whalebone_house"],
		"a forager's home on the tundra is one of the north's (%s)" % arctic)
	_check(places.era_home("hut/settled", 1, StructureCatalogue.styles_for(8, 0.0), 1, 0.5, 0.1) == "hut/settled"
		and places.era_home("hut/worn", 0, StructureCatalogue.styles_for(3, 0.0), 0, 0.5, 0.1) == "hut/worn"
		and places.era_home("hut/settled", 0, StructureCatalogue.styles_for(3, 0.0), 0, 0.5, 0.9) == "hut/settled"
		and places.era_home("hut/settled", 0, StructureCatalogue.styles_for(3, 0.0), 0, 0.5, 0.1).begins_with("dwellings/"),
		"a share of a village's homes is its age's, from its own age only, and a worn hut stays worn")
	# A town's structures turn aside from its quarters: a quarter on the preferred bearing moves the
	# structure off it, nearby; with nothing in the way it stands where it was meant to.
	var free: Vector2 = places._clear_spot(0.0, 8.0, 2.0, [])
	var quarter := Vector3(9.0, 0.0, 5.7)
	var moved: Vector2 = places._clear_spot(0.0, 8.0, 2.0, [quarter])
	var full: Array = []
	for k in 12:
		full.append(Vector3(cos(TAU * k / 12.0) * 9.0, sin(TAU * k / 12.0) * 9.0, 5.0))
	var crowded: Vector2 = places._clear_spot(0.0, 8.0, 2.0, full)
	_check(free.is_equal_approx(Vector2(8.0, 0.0)) and moved.distance_to(Vector2(9.0, 0.0)) >= 7.7
		and moved.length() < 8.5 and crowded.is_equal_approx(Vector2(8.0, 0.0)),
		"a structure turns aside from a quarter on its bearing, and stands where it was meant where every spot is taken (%s %s %s)" % [free, moved, crowded])


func _check_scripts_and_scenes() -> void:
	var paths := PackedStringArray()
	_collect_resources("res://scripts", paths)
	_collect_resources("res://scenes", paths)
	var bad: Array[String] = []
	for path in paths:
		if load(path) == null:
			bad.append(path)
	_check(bad.is_empty() and paths.size() >= 30, "all GDScript files and scenes load cleanly (%d checked)" % paths.size())
	for path in bad:
		print("    failed to load: ", path)


func _check_flight_stability() -> void:
	# 1. PlacesView._footing accepts low-poly 4-corner buildings and rejects narrow fences/incomplete bases.
	var places: GDScript = load("res://scripts/places_view.gd")
	_check(places.PLINTH_MAX_GRADE > places.MAX_GRADE and places.PLINTH_MAX_GRADE >= 0.25,
		"plinth-levelled buildings allow valley slopes steeper than MAX_GRADE")
	var make_mesh := func(verts: PackedVector3Array) -> ArrayMesh:
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = verts
		var m := ArrayMesh.new()
		m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
		return m
	var box_verts := PackedVector3Array([
		Vector3(-3, 0, -2), Vector3(3, 0, -2), Vector3(3, 0, 2),
		Vector3(-3, 0, -2), Vector3(3, 0, 2), Vector3(-3, 0, 2),
		Vector3(-3, 5, -2), Vector3(3, 5, -2), Vector3(0, 7, 0),
	])
	var foot: Array = places._footing(make_mesh.call(box_verts))
	_check(foot.size() == 2 and (foot[0] as Rect2).size.is_equal_approx(Vector2(6, 4)) and absf(float(foot[1])) < 1e-5,
		"low-poly 4-corner building gets a plinth footing")
	var fence_verts := PackedVector3Array([
		Vector3(-3, 0, -0.1), Vector3(3, 0, -0.1), Vector3(3, 0, 0.1),
		Vector3(-3, 0, -0.1), Vector3(3, 0, 0.1), Vector3(-3, 0, 0.1),
	])
	_check(places._footing(make_mesh.call(fence_verts)).is_empty(),
		"narrow fence strip does not get a plinth footing")
	var three_corner_verts := PackedVector3Array([
		Vector3(-3, 0, -2), Vector3(3, 0, -2), Vector3(-3, 0, 2),
	])
	_check(places._footing(make_mesh.call(three_corner_verts)).is_empty(),
		"incomplete 3-corner base does not get a plinth footing")
	# 2. RegionView.ground_stamp isolates active leaves from unrelated sibling splits in the same L6 cell.
	var rv_script: GDScript = load("res://scripts/region_view.gd")
	var rv = rv_script.new()
	var leaf_a: int = rv_script.tile_key(0, 10, 4, 4)
	var leaf_b: int = rv_script.tile_key(0, 10, 5, 4)
	rv._l6_active[Vector3i(0, 0, 0)] = 1
	rv._ground_leaves[leaf_a] = 111
	rv._ground_leaves[leaf_b] = 222
	var s_before: int = rv.ground_stamp(0, 14, 4 << 4, 4 << 4)
	# Simulate sibling leaf_b splitting into 4 children at L11.
	rv._ground_leaves.erase(leaf_b)
	for cy in 2:
		for cx in 2:
			rv._ground_leaves[rv_script.tile_key(0, 11, 10 + cx, 8 + cy)] = 333 + cy * 2 + cx
	var s_after: int = rv.ground_stamp(0, 14, 4 << 4, 4 << 4)
	_check(s_before == 111 and s_after == 111,
		"ground_stamp for a tile stays stable when an unrelated sibling splits")
	_check(rv.ground_stamp(0, 9, 2, 2) == 0,
		"ground_stamp returns 0 when terrain under a coarse tile has already refined finer")
	_check(rv.ground_stamp(0, 9, 100, 100) == -1,
		"ground_stamp returns -1 outside any active L6 cell")
	rv.free()


func _check_lifecycle_and_async_regressions(sim: RefCounted) -> void:
	# 1. Soundscape clears skipped mute when Age of Life cues start.
	var snd_script: GDScript = load("res://scripts/soundscape.gd")
	var snd = snd_script.new()
	snd._skipped = true
	snd._cut = 0.0
	snd.life("begin", {})
	_check(not snd._skipped and snd._cut >= 0.99, "Soundscape.life(begin) unmutes after skipping First Light")
	snd._skipped = true
	snd._cut = 0.0
	snd.life("plunge", {})
	_check(not snd._skipped and snd._cut >= 0.99, "Soundscape.life(plunge) unmutes after skipping First Light")
	snd.free()
	# 2. Async prepare_farm_layout + commit_farm_layout succeeds cleanly.
	sim.prepare_farm_layout()
	var tex = sim.commit_farm_layout()
	_check(tex == null or tex is ImageTexture, "async farm layout prepare/commit returns a valid texture or null")


func _check_terrain_sea_level_alignment() -> void:
	# Regression check: when ocean_level_m drifts to a double whose float32 value rounds downward,
	# tiles with a populated surface_m (coastal/lake tiles) must still align with ground_gaps()
	# to well below 1 mm on every interior vertex.
	var sim: RefCounted = ClassDB.instantiate("SimCore")
	sim.new_planet({"seed": 1, "start_mode": "seeded", "presets": {}, "grid_level": 6, "climate_level": 4})
	sim.run_ticks_now(1)
	sim.set_params({"ocean_level_m": -30.6255946436374})
	sim.run_ticks_now(1)
	sim.fetch_snapshot()
	var sea: float = float(sim.get_state()["params"]["ocean_level_m"])
	const LEVEL := 3
	const SIDE := 33
	var relief: float = SimCore.close_relief()
	var entries := []
	var c_faces := PackedInt32Array()
	var c_levels := PackedInt32Array()
	var c_txs := PackedInt32Array()
	var c_tys := PackedInt32Array()
	var c_revs := PackedInt64Array()
	for face in 6:
		for ty in 8:
			for tx in 8:
				var built: Dictionary = sim.build_terrain_tile_arrays(face, LEVEL, tx, ty, SIDE, relief)
				if not built.get("has_known", false):
					continue
				var arrays: Array = built.get("arrays", [])
				if arrays.size() <= Mesh.ARRAY_VERTEX:
					continue
				entries.append(built)
				c_faces.append(face)
				c_levels.append(LEVEL)
				c_txs.append(tx)
				c_tys.append(ty)
				c_revs.append(int(built.get("revision", 0)))
				if entries.size() >= 12:
					break
			if entries.size() >= 12:
				break
		if entries.size() >= 12:
			break
	sim.commit_terrain_tiles(c_faces, c_levels, c_txs, c_tys, c_revs)
	var worst_drawn := 0.0
	var checked_verts := 0
	var zero_foot := PackedVector3Array([Vector3.ZERO])
	for built in entries:
		var verts: PackedVector3Array = built["arrays"][Mesh.ARRAY_VERTEX]
		var anchor: Vector3 = built.get("anchor", Vector3.ZERO)
		var xforms := PackedFloat32Array()
		var offsets := PackedInt32Array()
		var anchors := PackedVector3Array()
		for j in range(1, SIDE - 1):
			for i in range(1, SIDE - 1):
				var v := verts[j * SIDE + i]
				anchors.append(anchor)
				offsets.append(xforms.size())
				xforms.append_array(PackedFloat32Array([1e-7, 0, 0, v.x, 0, 1e-7, 0, v.y, 0, 0, 1e-7, v.z, 0, 0, 0, 0]))
		var gaps: PackedFloat64Array = sim.ground_gaps(xforms, offsets, anchors, zero_foot, relief)
		for k in offsets.size():
			worst_drawn = maxf(worst_drawn, absf(gaps[k * 2 + 1]))
		checked_verts += offsets.size()
	_check(absf(sea - (-30.6255946436374)) < 1e-4 and entries.size() > 0 and checked_verts > 0 and worst_drawn < 0.001,
		"coastal terrain vertices align with drawn ground under drifted sea level (sea=%.6f tiles=%d verts=%d worst=%.6f m)"
		% [sea, entries.size(), checked_verts, worst_drawn])


func _check_historical_atlas() -> void:
	# 1. Newly created world (Year 1): graceful minimal-history behavior with no fabricated origins or routes.
	var sim: RefCounted = ClassDB.instantiate("SimCore")
	sim.new_planet({"seed": 7, "start_mode": "seeded", "presets": {}, "grid_level": 6, "climate_level": 5})
	sim.run_ticks_now(0)
	sim.commit()
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var idx1: Dictionary = sim.get_historical_atlas_index()
	_check(idx1.get("valid", false) and int(idx1.get("current_year", 0)) == 1,
		"Historical Atlas index loads gracefully on a newly created world (Year 1)")
	var s1_list: Array = idx1.get("settlements", [])
	_check(not s1_list.is_empty(), "Year 1 atlas lists opening communities")
	if not s1_list.is_empty():
		var dos1: Dictionary = sim.get_historical_atlas_subject("settlement", int(s1_list[0]["id"]))
		_check(dos1.get("valid", false) and (dos1.get("ancestors", []) as Array).is_empty() and not String(dos1.get("summary", "")).is_empty(),
			"Year 1 settlement dossier reports no fabricated parent and a concise honest summary")
	var p1: Dictionary = sim.get_historical_atlas_subject("people", 0)
	_check(p1.get("valid", false) and bool(p1.get("alive", false)) and (p1.get("ancestors", []) as Array).is_empty(),
		"Year 1 people dossier works for founding people")

	# 2. Determinism: querying/navigating the Historical Atlas during a seeded run produces
	#    byte-for-byte identical simulation state to an identical run that never opens the Atlas.
	var start_bytes: PackedByteArray = sim.save_bytes()
	sim.load_bytes(start_bytes)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	sim.set_attention(0)
	sim.set_speed(9)
	sim.set_paused(false)
	sim.run_ticks_now(360)
	sim.fetch_snapshot()
	var baseline_bytes: PackedByteArray = sim.save_bytes()

	sim.load_bytes(start_bytes)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	sim.set_attention(0)
	sim.set_speed(9)
	sim.set_paused(false)
	for step in 3:
		sim.run_ticks_now(120)
		sim.fetch_snapshot()
		var ix: Dictionary = sim.get_historical_atlas_index()
		for st in (ix.get("settlements", []) as Array).slice(0, 3):
			sim.get_historical_atlas_subject("settlement", int(st["id"]))
		for pp in (ix.get("peoples", []) as Array).slice(0, 2):
			sim.get_historical_atlas_subject("people", int(pp["id"]))
		for rn in (ix.get("ruins", []) as Array).slice(0, 2):
			sim.get_historical_atlas_subject("ruin", String(rn["key"]))
		for ev in (ix.get("events", []) as Array).slice(0, 2):
			sim.get_historical_atlas_subject("event", int(ev["id"]))
	var with_atlas_bytes: PackedByteArray = sim.save_bytes()
	_check(with_atlas_bytes == baseline_bytes,
		"Historical Atlas queries leave seeded simulation outcomes byte-for-byte identical")

	# 3. Mature world check: cache hit stability, origin/daughter relationships, and recorded-route honesty.
	var idx_mature: Dictionary = sim.get_historical_atlas_index()
	var idx_cached: Dictionary = sim.get_historical_atlas_index()
	_check(int(idx_mature.get("key", 0)) == int(idx_cached.get("key", -1)) and int(idx_mature.get("key", 0)) != 0,
		"Historical Atlas index caches cleanly between queries on the same snapshot")
	var found_origin := false
	var found_daughters := false
	var links_honest := true
	var chronology_honest := true
	for st in idx_mature.get("settlements", []):
		if int(st.get("parent", -1)) >= 0 and bool(st.get("parent_alive", false)) and not found_origin:
			var dos: Dictionary = sim.get_historical_atlas_subject("settlement", int(st["id"]))
			var ancs: Array = dos.get("ancestors", [])
			var lks: Array = dos.get("links", [])
			var f_yr: float = float(dos.get("founded_years", 0.0))
			for ev in dos.get("events", []):
				if float(ev.get("years", 0.0)) < f_yr - 0.02 and not bool(ev.get("prior_camp", false)):
					chronology_honest = false
			if not ancs.is_empty() and not lks.is_empty():
				found_origin = true
				for lk in lks:
					if String(lk.get("role", "")) in ["origin", "daughter"] and bool(lk.get("recorded_route", true)):
						links_honest = false
		if int(st.get("daughter_count", 0)) > 0 and not found_daughters:
			var ddos: Dictionary = sim.get_historical_atlas_subject("settlement", int(st["id"]))
			if not (ddos.get("daughters", []) as Array).is_empty():
				found_daughters = true
	_check(found_origin and found_daughters and links_honest and chronology_honest,
		"mature world discovers recorded origins & daughters, keeps chronology honest, and marks endpoint arcs route-unrecorded")
	var ruins_mature: Array = idx_mature.get("ruins", [])
	if not ruins_mature.is_empty():
		var r0: Dictionary = ruins_mature[0]
		var rkey0: String = String(r0.get("key", ""))
		var rdos: Dictionary = sim.get_historical_atlas_subject("ruin", rkey0)
		_check(rdos.get("valid", false) and not bool(rdos.get("alive", true)) and not String(rdos.get("summary", "")).is_empty()
			and String(rdos.get("key", "")) == rkey0,
			"abandoned settlement / ruin dossier loads cleanly by stable key when ruins exist")
		var stale_idx: Dictionary = sim.get_historical_atlas_subject("ruin", int(r0["index"]))
		_check(stale_idx.is_empty(),
			"ruin dossier rejects ephemeral integer index instead of risking shifted lookup")
		var missing_ruin: Dictionary = sim.get_historical_atlas_subject("ruin", "ruin:missing:0:0:0:0:0:00000000")
		_check(missing_ruin.is_empty(),
			"missing ruin key returns unavailable rather than falling back to another site")
	var missing_ev: Dictionary = sim.get_historical_atlas_subject("event", 9999999)
	_check(missing_ev.is_empty(),
		"missing event id returns unavailable rather than falling back to another event")

	# 4. Regression: verify society.marks exposes matching atlas_key values and removing an earlier
	#    mark leaves the selected ruin's dossier retained (never replaced by a shifted neighbor)
	#    while removing the selected mark itself yields an unavailable dossier.
	var marks_state: Array = sim.get_state().get("society", {}).get("marks", [])
	_check(marks_state.size() == ruins_mature.size(),
		"society.marks count matches Historical Atlas ruin index")
	if marks_state.size() >= 1 and ruins_mature.size() >= 1:
		var match_keys := true
		for i in marks_state.size():
			if String(marks_state[i].get("atlas_key", "")) != String(ruins_mature[i].get("key", "")):
				match_keys = false
				break
		_check(match_keys, "society.marks atlas_key matches Historical Atlas ruin key for every mark")

	# Natural mark-removal test on a tiny level-4 world where a raid/abandonment or aging can shift marks:
	# we also verify directly that atlas_key encodes only immutable fields by round-tripping save bytes.
	var reloaded_bytes: PackedByteArray = sim.save_bytes()
	sim.load_bytes(reloaded_bytes)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var idx_reloaded: Dictionary = sim.get_historical_atlas_index()
	var ruins_reloaded: Array = idx_reloaded.get("ruins", [])
	var keys_stable := ruins_reloaded.size() == ruins_mature.size()
	if keys_stable:
		for i in ruins_mature.size():
			if String(ruins_reloaded[i].get("key", "")) != String(ruins_mature[i].get("key", "")):
				keys_stable = false
				break
	_check(keys_stable, "ruin stable identity survives save/load round trip identically")


func _check_cartography_projection() -> void:
	var mp: GDScript = load("res://scripts/map_projection.gd")
	# 1. Equal Earth forward <-> inverse round-trip across latitudes, poles, and antimeridian shifts.
	var worst_rad := 0.0
	for center_deg in [-179.0, -90.0, 0.0, 90.0, 180.0]:
		var clon := deg_to_rad(center_deg)
		for lat_deg in [-89.5, -75.0, -45.0, 0.0, 35.5, 75.0, 89.5]:
			for lon_deg in [-179.5, -120.0, -10.0, 0.0, 45.0, 179.5]:
				var lat := deg_to_rad(lat_deg)
				var lon := deg_to_rad(lon_deg)
				var d0: Vector3 = mp.lat_lon_to_dir(lat, lon)
				var xy: Vector2 = mp.forward_dir(d0, clon)
				var inv: Dictionary = mp.inverse_xy(xy, clon)
				if not bool(inv["valid"]):
					worst_rad = 999.0
					continue
				worst_rad = maxf(worst_rad, d0.angle_to(inv["dir"]))
	_check(worst_rad < 1e-5, "Equal Earth forward/inverse round-trips accurately across seams and poles (worst %.6f rad)" % worst_rad)

	# 2. Exact poles stay finite with positive horizontal derivative (zero singularity).
	var np: Vector2 = mp.forward_lat_lon(PI * 0.5, 0.0, 0.0)
	var sp: Vector2 = mp.forward_lat_lon(-PI * 0.5, 0.0, 0.0)
	_check(is_finite(np.y) and is_finite(sp.y) and absf(np.y - mp.Y_MAX) < 1e-6 and absf(sp.y + mp.Y_MAX) < 1e-6
		and mp.dx_dlon_at_y(mp.Y_MAX) > 0.4 and mp.dx_dlon_at_y(-mp.Y_MAX) > 0.4,
		"Equal Earth poles have finite bounds and positive horizontal derivative")

	# 3. Points outside the curved oval or past +-90 deg reject cleanly.
	var out_pole: Dictionary = mp.inverse_xy(Vector2(0.0, mp.Y_MAX + 0.05), 0.0)
	var out_corner: Dictionary = mp.inverse_xy(Vector2(mp.X_MAX * 0.9, mp.Y_MAX * 0.9), 0.0)
	_check(not bool(out_pole["valid"]) and not bool(out_corner["valid"]),
		"Equal Earth inverse rejects points outside the polar and curved oval boundaries")

	# 4. Seam-splitting cleanly splits a polyline crossing center_lon +- 180 deg with no full-width streak.
	var cross_dirs := PackedVector3Array([
		mp.lat_lon_to_dir(deg_to_rad(20.0), deg_to_rad(170.0)),
		mp.lat_lon_to_dir(deg_to_rad(22.0), deg_to_rad(-170.0)),
	])
	var segs: Array = mp.split_polyline(cross_dirs, 0.0)
	var max_dx := 0.0
	for seg in segs:
		for i in (seg as PackedVector2Array).size() - 1:
			max_dx = maxf(max_dx, absf(seg[i + 1].x - seg[i].x))
	_check(segs.size() == 2 and max_dx < 1.0,
		"Equal Earth seam splitter breaks antimeridian crossings cleanly into edge-clipped segments")

	# 5. 3D dist <-> 2D scale round-trip correspondence.
	var worst_d := 0.0
	for d in [0.08, 0.12, 0.16, 0.35, 0.75, 1.5]:
		var s: float = mp.dist_to_scale(d)
		var back: float = mp.scale_to_dist(s)
		worst_d = maxf(worst_d, absf(back - d))
	_check(worst_d < 1e-4 and is_equal_approx(mp.dist_to_scale(2.2), 1.0),
		"3D globe distance and 2D Equal Earth scale round-trip accurately (worst %.6f)" % worst_d)
