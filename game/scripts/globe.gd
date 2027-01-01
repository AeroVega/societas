# The globe view: the surface, data textures, and atmosphere rim.
# It only displays snapshots; it never computes simulation values.
#
# Two surfaces share the same textures and uniforms. The smooth one (cell
# centers joined in triangles) is what the player sees: no visible hexes.
# Developer mode swaps in the hex-fan surface, which shows each raw cell.
class_name Globe
extends Node3D

const OVERLAYS := ["True colour", "Temperature", "Rainfall", "Biomes", "Winds", "Ice cover", "Ocean currents", "Hardships", "Plates", "Knowledge"]
const HARDSHIPS := 7
const PLATES := 8
const KNOWLEDGE := 9  # Capabilities You Can See: where a capability spread, and when
# A Ledger for a Growing World: Part 2's society views, overlay SOCIETY + i (sim/ledger.h's View).
const SOCIETY := 10
const SOCIETY_VIEWS := ["Population", "Peoples", "Settlements", "Trade", "Food", "Capabilities", "Beliefs", "Speech", "Conflict", "Crops and herds"]
const MAX_PLATES := 24
const WINDS := 4
const CURRENTS := 6
const MAX_LAVA := 16
# Close-range surface detail, twenty layers each (surface_detail.gdshaderinc).
const SURFACE_ALBEDO := preload("res://assets/textures/surface_albedo.png")
const SURFACE_NORMAL := preload("res://assets/textures/surface_normal.png")
const EXAGGERATION := 30.0

var overlay := 0
var raw_cells := false  # developer mode: crisp per-cell rendering
var _smooth := Node3D.new()
var _cells: MeshInstance3D
var _smooth_material: ShaderMaterial
var _smooth_solid_material: ShaderMaterial
var _sh_smooth_true: Shader
var _sh_smooth_full: Shader
var _sh_solid_true: Shader
var _sh_solid_full: Shader
var _cells_material: ShaderMaterial
var _smooth_tiles: Array[Dictionary] = []  # {node, base_aabb, dir, ang, cover, region_vis, horizon_culled}
var _cloud_tiles: Array[Dictionary] = []   # {node, dir, ang, horizon_culled}
var _clouds_inside := false
var _cull_cam_dir := Vector3.ZERO
var _cull_cam_dist := -1.0
var _cull_disp := -1.0
var _disp_headroom := 0.3
var _max_elev_m := 15000.0
var _ocean_level_m := 0.0
var _radius_m := 6371000.0
var _region_dir := Vector3.UP
var _region_angle := 0.0
var _region_cut := false
var _atmosphere: MeshInstance3D
var _atmo_material: ShaderMaterial
var _horizon_sky: MeshInstance3D
var _horizon_material: ShaderMaterial
var _horizon_alt_ok := true
var _horizon_aloft := false
var _air_on := 0.0
var _clouds := Node3D.new()
var _cloud_material: ShaderMaterial
var _sun: MeshInstance3D
var _sun_material: ShaderMaterial
var _tex_a: ImageTexture
var _tex_b: ImageTexture
var _tex_c: ImageTexture
var _tex_d: Texture2D
var _season_easer: SeasonEaserRD
var _tex_e: ImageTexture
var _e_key := -1              # texture E's key as last uploaded (0: it changes every snapshot)
var _air_tex_on := true       # false when data_e has zero ash/haze/steam (e_key != 0)
var _tex_f: ImageTexture      # life's arrival, its cover, wet ground (sprint 5)
var _tex_g: ImageTexture      # Part 2: soil water, fields, crops, floods (sprint 6)
var _tex_h: ImageTexture      # Part 2: zero-alloc per-hex culture id, secondary id, pop density, flags
var _tex_known: ImageTexture  # Part 2: per-hex known-land inward ramp (0 unknown, 64..255 known)
var _tex_lake: ImageTexture   # Part 2: per-hex lake surface (m), salinity, log10(area_km2), presence
var _lake_key := 0
var _tex_marks: ImageTexture        # lava, ejecta and the ground's own colour (_sync_marks)
var _relief_chart: Texture2DArray   # the planet's broad ground, a cube face a layer
static var _paint_noise: ImageTexture3D  # the painter's smooth noise (SimCore.paint_noise_slices)
static var _worn_land: ImageTexture  # the sheet of worn country laid over it (SimCore.worn_land_image)
var _relief_waters: Texture2DArray  # and its lakes
var _marks_planet := -1
var _marks_key := -1
var _marks_ms := -100000
var _chart_key := -1
var _marks_task := -1
var _marks_made := {}
var _marks_from := []             # [SimCore, state] as last seen
var _tile_cover_tex: ImageTexture  # 384x64 R8 active terrain L6 coverage
var _tile_cover_bytes := PackedByteArray()
var _tile_cover_on := false
var _known_key := 0
var _terrain_noise_tex: ImageTexture
var _terrain_normal_tex: ImageTexture
var _water_normal_tex: ImageTexture
var _g_key := 0
var _h_key := 0
var _g_upload_ms := 0
var _h_upload_ms := 0
var _b_upload_ms := 0
var _b_key := -1
var _c_upload_ms := 0
var _d_upload_ms := 0
var _e_upload_ms := 0
var _f_upload_ms := 0
var _cloud_ocean_sent := NAN
var _surface_params := {}
var _globe_tile_shadows := true
const G_UPLOAD_MS := 200  # texture G goes up at most five times a second (a season flies by at speed)
var _f_key := -1
var _ad_key := -1             # textures A, B, D's key as last uploaded (0: they change every snapshot)
var _ad_upload_ms := 0
var _ad_overlay := -1
var _c_key := -1              # texture C's key (slopes + annual precip: constant across Part 2 weekly seasons)
var ad_uploads := 0           # how many times A to D went to the GPU (tests and the benchmark)
var eon_myr := 0.0            # the planet's age shown (million years): the clock, or the journey's (scripts/life)
var _hard_age := 0.0
var _known_shown := true
var _open_world := false     # nothing is uncharted: worldbuilding's land (region_view.gd)
var _veil := 1.0             # how far the veil over the unknown has come down
var _region_look := Vector2.ZERO
var film_eon := -1.0          # the age the journey through the ages shows; negative follows the clock
var exaggeration_now := EXAGGERATION  # lower in the close-up view of the homeland
var _extra: Array[ShaderMaterial] = []  # other surfaces drawn from the same data (the region patch)
var _img_c: Image             # the latest annual rainfall data, for the ripple
var _ripple_base: Image
var _ripple_until := 0
const RIPPLE_MS := 7000
var _tex_size := Vector2i.ZERO
var _grid_generation := -1
var _cells_generation := -1
var _sim: RefCounted
var _life_marker_on := false
var season_cos := 0.0  # the illustrative season shown, for the mini maps
var show_clouds := true
var _forecast_hides_clouds := false
var _air_shown := 1.0           # set_sky_shown
var _atmo_strength := 0.6
var show_sun := true
var sun_dir_shown := Vector3.RIGHT
var day_night_shown := 1.0


func terrain_noise() -> Texture2D:
	return _terrain_noise_tex


func _ready() -> void:
	_build_procedural_noise_textures()
	_sh_smooth_true = load("res://assets/shaders/globe_true.gdshader")
	_sh_smooth_full = load("res://assets/shaders/globe.gdshader")
	_sh_solid_true = load("res://assets/shaders/globe_true_solid.gdshader")
	_sh_solid_full = load("res://assets/shaders/globe_solid.gdshader")
	_smooth_material = _surface_material("res://assets/shaders/globe_true.gdshader")
	_bind_procedural_textures(_smooth_material)
	_smooth_solid_material = _surface_material("res://assets/shaders/globe_true_solid.gdshader")
	_bind_procedural_textures(_smooth_solid_material)
	_cells_material = _surface_material("res://assets/shaders/globe_cells.gdshader")
	_smooth.name = "Surface"
	add_child(_smooth)
	_cells = _surface_instance("RawCells", _cells_material)
	_cells.visible = false

	# Clouds share the smooth mesh, on a shell above the surface.
	_cloud_material = _surface_material("res://assets/shaders/clouds.gdshader")
	_cloud_material.set_shader_parameter("terrain_noise_tex", _terrain_noise_tex)
	_cloud_material.set_shader_parameter("cloud_volume", AirView.volume())
	_clouds.name = "Clouds"
	add_child(_clouds)

	# The star, far out along the sun direction.
	_sun_material = ShaderMaterial.new()
	_sun_material.shader = load("res://assets/shaders/sun.gdshader")
	var quad := QuadMesh.new()
	quad.size = Vector2(1, 1)
	_sun = MeshInstance3D.new()
	_sun.name = "Sun"
	_sun.mesh = quad
	_sun.material_override = _sun_material
	_sun.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_sun.custom_aabb = AABB(Vector3(-50, -50, -50), Vector3(100, 100, 100))
	add_child(_sun)

	_atmo_material = ShaderMaterial.new()
	_atmo_material.shader = load("res://assets/shaders/atmosphere.gdshader")
	var sphere := SphereMesh.new()
	sphere.radius = 1.036
	sphere.height = 2.072
	sphere.radial_segments = 96
	sphere.rings = 48
	_atmosphere = MeshInstance3D.new()
	_atmosphere.name = "Atmosphere"
	_atmosphere.mesh = sphere
	_atmosphere.material_override = _atmo_material
	_atmosphere.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_atmosphere)

	_horizon_material = ShaderMaterial.new()
	_horizon_material.shader = load("res://assets/shaders/horizon_sky.gdshader")
	_horizon_material.render_priority = -30   # behind the air pass (air_view.gd)
	var sky_sphere := SphereMesh.new()
	sky_sphere.radius = 1.034
	sky_sphere.height = 2.068
	sky_sphere.radial_segments = 32
	sky_sphere.rings = 16
	_horizon_sky = MeshInstance3D.new()
	_horizon_sky.name = "HorizonSky"
	_horizon_sky.mesh = sky_sphere
	_horizon_sky.material_override = _horizon_material
	_horizon_sky.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_horizon_sky)


static var _shared_terrain_noise_tex: ImageTexture
static var _shared_terrain_normal_tex: ImageTexture
static var _shared_water_normal_tex: ImageTexture

# Generates seamless, mipmapped FastNoiseLite textures once per run for
# world-space triplanar terrain detail, ridge normals, and dual-layer ocean ripples.
func _build_procedural_noise_textures() -> void:
	if _shared_terrain_noise_tex != null and _shared_terrain_normal_tex != null and _shared_water_normal_tex != null:
		_terrain_noise_tex = _shared_terrain_noise_tex
		_terrain_normal_tex = _shared_terrain_normal_tex
		_water_normal_tex = _shared_water_normal_tex
		return
	const SZ := 256
	var fbm_noise := FastNoiseLite.new()
	fbm_noise.seed = 4091
	fbm_noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	fbm_noise.frequency = 0.022
	fbm_noise.fractal_type = FastNoiseLite.FRACTAL_FBM
	fbm_noise.fractal_octaves = 5
	fbm_noise.fractal_lacunarity = 2.05
	fbm_noise.fractal_gain = 0.52

	var ridge_noise := FastNoiseLite.new()
	ridge_noise.seed = 7331
	ridge_noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	ridge_noise.frequency = 0.026
	ridge_noise.fractal_type = FastNoiseLite.FRACTAL_RIDGED
	ridge_noise.fractal_octaves = 4
	ridge_noise.fractal_lacunarity = 2.1
	ridge_noise.fractal_gain = 0.55

	var grain_noise := FastNoiseLite.new()
	grain_noise.seed = 9187
	grain_noise.noise_type = FastNoiseLite.TYPE_SIMPLEX
	grain_noise.frequency = 0.065
	grain_noise.fractal_type = FastNoiseLite.FRACTAL_FBM
	grain_noise.fractal_octaves = 3

	var img_r := fbm_noise.get_seamless_image(SZ, SZ)
	var img_g := ridge_noise.get_seamless_image(SZ, SZ)
	var img_b := grain_noise.get_seamless_image(SZ, SZ)

	var packed := PackedByteArray()
	packed.resize(SZ * SZ * 3)
	var br := img_r.get_data()
	var bg := img_g.get_data()
	var bb := img_b.get_data()
	for i in SZ * SZ:
		packed[3 * i + 0] = br[i]
		packed[3 * i + 1] = bg[i]
		packed[3 * i + 2] = bb[i]
	var noise_img := Image.create_from_data(SZ, SZ, false, Image.FORMAT_RGB8, packed)
	noise_img.generate_mipmaps()
	_terrain_noise_tex = ImageTexture.create_from_image(noise_img)

	# Terrain bump normal map from ridged + FBM height blend.
	var bump_bytes := PackedByteArray()
	bump_bytes.resize(SZ * SZ)
	for i in SZ * SZ:
		bump_bytes[i] = clampi(int(round(0.45 * float(br[i]) + 0.55 * float(bg[i]))), 0, 255)
	var terrain_n := Image.create_from_data(SZ, SZ, false, Image.FORMAT_L8, bump_bytes)
	terrain_n.bump_map_to_normal_map(4.2)
	terrain_n.generate_mipmaps()
	_terrain_normal_tex = ImageTexture.create_from_image(terrain_n)

	# Seamless ocean ripple normal map.
	var wave_noise := FastNoiseLite.new()
	wave_noise.seed = 20261
	wave_noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	wave_noise.frequency = 0.045
	wave_noise.fractal_type = FastNoiseLite.FRACTAL_FBM
	wave_noise.fractal_octaves = 4
	wave_noise.fractal_lacunarity = 2.15
	wave_noise.fractal_gain = 0.50
	var water_n := wave_noise.get_seamless_image(SZ, SZ)
	water_n.bump_map_to_normal_map(3.0)
	water_n.generate_mipmaps()
	_water_normal_tex = ImageTexture.create_from_image(water_n)
	_shared_terrain_noise_tex = _terrain_noise_tex
	_shared_terrain_normal_tex = _terrain_normal_tex
	_shared_water_normal_tex = _water_normal_tex


func _bind_procedural_textures(m: ShaderMaterial) -> void:
	# The close-range surface detail (surface_detail.gdshaderinc), built in Blender by
	# game/assets/art/src/surface_textures.py; a shader without the uniforms ignores them.
	m.set_shader_parameter("surface_albedo", SURFACE_ALBEDO)
	m.set_shader_parameter("surface_normal", SURFACE_NORMAL)
	m.set_shader_parameter("terrain_noise_tex", _terrain_noise_tex)
	m.set_shader_parameter("terrain_normal_tex", _terrain_normal_tex)
	m.set_shader_parameter("water_normal_tex", _water_normal_tex)
	m.set_shader_parameter("canopy_noise", _terrain_noise_tex)   # (the same two, read with another filter)
	m.set_shader_parameter("canopy_slope", _terrain_normal_tex)


func _surface_material(shader_path: String) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = load(shader_path)
	Palette.apply(m)
	return m


func _surface_instance(node_name: String, material: ShaderMaterial, parent: Node3D = self) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.name = node_name
	mi.material_override = material
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	parent.add_child(mi)
	return mi


# Sets a uniform on both surfaces (and any surface added with add_surface_material).
# Skips unchanged values (especially Texture2D objects) so Vulkan does not rebuild
# material descriptor sets across ~20 surface and scenery materials on no-op writes.
func _set_surface(param: String, value) -> void:
	if _surface_params.has(param):
		var prev = _surface_params[param]
		if prev is Object or value is Object:
			if is_same(prev, value):
				return
		elif typeof(prev) == typeof(value) and prev == value:
			return
	_surface_params[param] = value
	_smooth_material.set_shader_parameter(param, value)
	_smooth_solid_material.set_shader_parameter(param, value)
	_cells_material.set_shader_parameter(param, value)
	for m in _extra:
		m.set_shader_parameter(param, value)


# Another surface drawn from the globe's data and uniforms (the region patch).
func add_surface_material(m: ShaderMaterial) -> void:
	Palette.apply(m)
	_bind_procedural_textures(m)
	_extra.append(m)
	for key in ["overlay", "night_level", "sun_dir", "day_night", "tau_air", "map_light", "flow_time", "season_cos",
			"current_shimmer", "ocean_level", "radius_m", "exaggeration", "eon_myr", "arrival_per_myr", "region_dir",
			"region_angle", "region_cut", "region_dim", "region_ring", "lava_sites", "lava_count", "lava_reach",
			"open_world", "life_grow", "hard_age_shown", "data_marks", "marks_on", "relief_chart", "relief_waters", "worn_land", "paint_noise", "relief_chart_on",
			"society_on", "culture_tex_on", "known_on", "lake_on", "tile_cover_on", "air_tex_on",
			"forecast_map", "forecast_ramp", "forecast_style", "forecast_steps", "forecast_sea_only", "forecast_on",
			"wonder_count", "wonder_heart", "wonder_east", "wonder_state", "wonder_map"]:
		var v = _smooth_material.get_shader_parameter(key)
		if v != null:
			m.set_shader_parameter(key, v)
	var tex := data_textures()
	if not tex.is_empty():
		for k in ["a", "b", "c", "d", "e", "f"]:
			m.set_shader_parameter("data_" + k, tex[k])
		if _tex_g != null:
			m.set_shader_parameter("data_g", _tex_g)
		if _tex_h != null:
			m.set_shader_parameter("data_h", _tex_h)
		if _tex_known != null:
			m.set_shader_parameter("data_known", _tex_known)
		if _tex_lake != null:
			m.set_shader_parameter("data_lake", _tex_lake)
		if _tile_cover_tex != null:
			m.set_shader_parameter("tile_cover", _tile_cover_tex)
		m.set_shader_parameter("tex_width", tex["width"])


# Rebuilds geometry when the grid changes (new planet or new level).
func sync_grid(sim: RefCounted, state: Dictionary) -> bool:
	_sim = sim
	var generation: int = state.get("grid_generation", -1)
	if generation == _grid_generation:
		return false
	_grid_generation = generation
	for layer in [_smooth, _clouds]:
		for old in layer.get_children():
			old.free()
	_smooth_tiles.clear()
	_cloud_tiles.clear()
	var i := 0
	for arrays in sim.get_smooth_tiles():
		var tile := _array_mesh(arrays)
		var base_aabb := tile.get_aabb()
		var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var reach := SimCore.tile_reach(verts, base_aabb.get_center(), true)
		var land := _surface_instance("Land%d" % i, _smooth_solid_material, _smooth)
		land.mesh = tile
		land.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if _globe_tile_shadows else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		land.custom_aabb = base_aabb.grow(_disp_headroom)
		_smooth_tiles.append({"node": land, "base_aabb": base_aabb, "dir": reach["dir"], "ang": reach["ang"], "cover": reach["cover"], "region_vis": true, "horizon_culled": false})
		i += 1
	var ci := 0
	for carrays in sim.get_cloud_tiles():
		var ctile := _array_mesh(carrays)
		var cbox := ctile.get_aabb()
		var creach := SimCore.tile_reach(carrays[Mesh.ARRAY_VERTEX], cbox.get_center(), false)
		var cloud := _surface_instance("Cloud%d" % ci, _cloud_material, _clouds)
		cloud.mesh = ctile
		cloud.custom_aabb = cbox.grow(0.060) # shell radius 1.016, and lifted over mountains
		cloud.visible = not _clouds_inside
		_cloud_tiles.append({"node": cloud, "dir": creach["dir"], "ang": creach["ang"], "horizon_culled": false})
		ci += 1
	_cull_cam_dist = -1.0
	_apply_region_tiles()
	if raw_cells:
		_build_cells()
	return true


# The hex-fan mesh is built only when developer mode first needs it.
func _build_cells() -> void:
	if _sim == null or _cells_generation == _grid_generation:
		return
	_cells_generation = _grid_generation
	_cells.mesh = _array_mesh(_sim.get_mesh_arrays())


func _array_mesh(arrays: Array) -> ArrayMesh:
	var mesh := ArrayMesh.new()
	var flags := Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, flags)
	return mesh


func set_raw_cells(on: bool) -> void:
	raw_cells = on
	if on:
		_build_cells()
	_cells.visible = on
	_smooth.visible = not on
	_sync_clouds()


# Uploads the snapshot's data textures and parameters via the zero-allocation C++
# GDExtension texture pipeline (persistent staging buffers + in-place ImageTexture::update).
func update_data(sim: RefCounted, state: Dictionary) -> void:
	var w: int = sim.get_texture_width()
	var h: int = sim.get_texture_height()
	if h <= 0:
		return
	var resized := _tex_a == null or _tex_size != Vector2i(w, h)
	var e_key: int = sim.get_texture_e_key()
	var e_changed := e_key == 0 or e_key != _e_key or _tex_e == null or resized
	var want_air_tex := e_key == 0
	if want_air_tex != _air_tex_on or resized:
		_air_tex_on = want_air_tex
		_set_surface("air_tex_on", 1.0 if want_air_tex else 0.0)
	var f_key: int = sim.get_texture_f_key()
	var f_changed := f_key == 0 or f_key != _f_key or _tex_f == null or resized
	# Sprint 12: A to D only when they changed (the frozen climate between its
	# weekly seasons, anything paused): 21 MB a snapshot not sent to the GPU.
	var ad_key: int = sim.get_texture_ad_key()
	var ad_changed := ad_key == 0 or ad_key != _ad_key or resized
	var c_key: int = sim.get_texture_c_key()
	var c_changed := c_key == 0 or c_key != _c_key or resized

	if resized:
		var now_r := Time.get_ticks_msec()
		_ad_key = ad_key
		_ad_upload_ms = now_r
		_ad_overlay = overlay
		_b_key = ad_key
		_b_upload_ms = now_r
		_c_key = c_key
		_c_upload_ms = now_r
		_d_upload_ms = now_r
		_e_key = e_key
		_e_upload_ms = now_r
		_f_key = f_key
		_f_upload_ms = now_r
		var img_a := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, sim.get_texture_a())
		var img_b := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, sim.get_texture_b())
		var img_c := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, sim.get_texture_c())
		var img_e := Image.create_from_data(w, h, false, Image.FORMAT_RGBA8, sim.get_texture_e())
		var img_f := Image.create_from_data(w, h, false, Image.FORMAT_RGBA8, sim.get_texture_f())
		_img_c = img_c
		_tex_a = ImageTexture.create_from_image(img_a)
		_tex_b = ImageTexture.create_from_image(img_b)
		_tex_c = ImageTexture.create_from_image(img_c)
		_tex_e = ImageTexture.create_from_image(img_e)
		_tex_f = ImageTexture.create_from_image(img_f)
		_tex_size = Vector2i(w, h)
		if _season_easer == null:
			_season_easer = SeasonEaserRD.new()
			_season_easer.try_init()
		var active_cells: int = mini(w * h, int(state.get("cell_count", w * h)))
		var grid_gen: int = int(state.get("grid_generation", -1))
		if _season_easer.is_active():
			_season_easer.update(sim.get_texture_a(), sim.get_texture_d(), w, h, active_cells, grid_gen, false)
			_tex_d = _season_easer.texture()
		else:
			var img_d := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, sim.get_texture_d())
			_tex_d = ImageTexture.create_from_image(img_d)
		for m in [_smooth_material, _smooth_solid_material, _cells_material, _cloud_material] + _extra:
			m.set_shader_parameter("data_a", _tex_a)
			m.set_shader_parameter("data_b", _tex_b)
			m.set_shader_parameter("data_c", _tex_c)
			m.set_shader_parameter("data_d", _tex_d)
			m.set_shader_parameter("data_e", _tex_e)
			m.set_shader_parameter("data_f", _tex_f)
			m.set_shader_parameter("tex_width", w)
			m.set_shader_parameter("arrival_per_myr", SimCore.society_rules()["arrival_per_myr"])
		if not _season_easer.is_active():
			sim.sync_gpu_textures(_tex_a, _tex_b, _tex_c, _tex_d, _tex_e, _tex_f, 8)   # with its cloud cover packed (clouds.gdshader)
	else:
		# Zero-allocation native C++ update into persistent staging Images -> ImageTexture.update().
		# While time runs, throttle dynamic rain/ash keys (key == 0) and stagger multi-channel
		# uploads across snapshots so no single frame uploads 20+ MB at once.
		var now_ms := Time.get_ticks_msec()
		var paused_now: bool = state.get("paused", false)
		var locked_now: bool = state.get("locked", false)
		var fast_p2: bool = int(state.get("era", 0)) != 0 and overlay == 0 and not paused_now and float(state.get("years_per_second", 0.0)) >= 2.5
		var ad_interval := 150 if ad_key == 0 else (650 if fast_p2 else (350 if int(state.get("era", 0)) != 0 else 100))
		var ad_due := paused_now or overlay != _ad_overlay or bool(state.get("stroke_limited", false)) or _ad_upload_ms == 0 or now_ms - _ad_upload_ms >= ad_interval
		var fresh_ad := ad_changed and ad_due
		var d_interval := 250 if ad_key == 0 else (650 if fast_p2 else (350 if int(state.get("era", 0)) != 0 else 200))
		var d_due := paused_now or overlay == 5 or overlay == 6 or overlay != _ad_overlay or _d_upload_ms == 0 or now_ms - _d_upload_ms >= d_interval
		var fresh_d := ad_changed and d_due
		if locked_now:   # D says how the snow in A comes in (season_ice): they go up together
			fresh_ad = fresh_ad or fresh_d
			fresh_d = fresh_ad
		# Stagger secondary heavy channels when running so one snapshot does not upload A+B+C+D+E+F together.
		var heavy := (1 if fresh_ad else 0) + (1 if fresh_d else 0)
		var c_due := paused_now or _c_upload_ms == 0 or (heavy == 0 and now_ms - _c_upload_ms >= 100)
		var fresh_c := c_changed and c_due
		if fresh_c:
			heavy += 1
		var b_interval := 250 if ad_key == 0 else (650 if fast_p2 else (350 if int(state.get("era", 0)) != 0 else G_UPLOAD_MS))
		var b_due := paused_now or overlay == 4 or (heavy == 0 and now_ms - _b_upload_ms >= b_interval)
		var fresh_b := (fresh_ad or ad_key != _b_key) and b_due
		if fresh_b:
			heavy += 1
		var e_due := paused_now or _e_upload_ms == 0 or (heavy <= 1 and now_ms - _e_upload_ms >= (150 if e_key == 0 else 0))
		var fresh_e := e_changed and e_due
		var f_due := paused_now or _f_upload_ms == 0 or (heavy <= 1 and now_ms - _f_upload_ms >= (150 if f_key == 0 else 0))
		var fresh_f := f_changed and f_due
		if fresh_ad:
			_ad_key = ad_key
			_ad_upload_ms = now_ms
			_ad_overlay = overlay
		if fresh_d:
			_d_upload_ms = now_ms
		if fresh_c:
			_c_key = c_key
			_c_upload_ms = now_ms
		if fresh_b:
			_b_key = ad_key
			_b_upload_ms = now_ms
		if fresh_e:
			_e_key = e_key
			_e_upload_ms = now_ms
		if fresh_f:
			_f_key = f_key
			_f_upload_ms = now_ms
		var mask := (1 if fresh_ad else 0) | (2 if fresh_b else 0) | (4 if fresh_c else 0) | (8 if fresh_d else 0) | (16 if fresh_e else 0) | (32 if fresh_f else 0)
		if fresh_d and locked_now:
			mask |= 64   # the clouds and the snow ease from the last season's to this one's
		if mask != 0:
			if (mask & 8) != 0 and _season_easer != null and _season_easer.is_active():
				var cpu_mask := mask & ~8
				if cpu_mask != 0:
					sim.sync_gpu_textures(_tex_a, _tex_b, _tex_c, null, _tex_e, _tex_f, cpu_mask)
				var raw_a: PackedByteArray = sim.get_texture_a() if (mask & 1) != 0 else PackedByteArray()
				var active_cells: int = mini(w * h, int(state.get("cell_count", w * h)))
				var grid_gen: int = int(state.get("grid_generation", -1))
				_season_easer.update(raw_a, sim.get_texture_d(), w, h, active_cells, grid_gen, (mask & 64) != 0)
			else:
				sim.sync_gpu_textures(_tex_a, _tex_b, _tex_c, _tex_d, _tex_e, _tex_f, mask)
			_show_seasons()
		ad_uploads += 1 if fresh_ad else 0

	# Texture G (Part 2): soil water, fields, crops, floods.
	var paused_gh: bool = state.get("paused", false)
	var now_gh := Time.get_ticks_msec()
	var gh_interval := 550 if (not paused_gh and overlay == 0 and float(state.get("years_per_second", 0.0)) >= 2.5) else 350
	var uploaded_gh := false
	var g_key: int = sim.get_texture_g_key()
	var g_due: bool = now_gh - _g_upload_ms >= gh_interval or paused_gh
	if g_key == 0:
		_set_surface("society_on", 0.0)
		_g_key = 0
	elif (g_key != _g_key and g_due) or _tex_g == null or _tex_g.get_size() != Vector2(w, h):
		_g_upload_ms = now_gh
		_g_key = g_key
		if _tex_g == null or _tex_g.get_size() != Vector2(w, h):
			var img_g := Image.create_from_data(w, h, false, Image.FORMAT_RGBA8, sim.get_texture_g())
			_tex_g = ImageTexture.create_from_image(img_g)
			for m in [_smooth_material, _smooth_solid_material, _cells_material] + _extra:
				m.set_shader_parameter("data_g", _tex_g)
		else:
			sim.sync_gpu_texture_g(_tex_g)
			uploaded_gh = true
		_set_surface("society_on", 1.0)

	# Texture H (Part 2): zero-alloc per-hex culture ID, secondary ID, population density, border/war flags.
	var h_key: int = sim.get_texture_h_key()
	var h_due: bool = paused_gh or (not uploaded_gh and now_gh - _h_upload_ms >= gh_interval)
	if h_key == 0:
		_set_surface("culture_tex_on", 0.0)
		_h_key = 0
	elif (h_key != _h_key and h_due) or _tex_h == null or _tex_h.get_size() != Vector2(w, h):
		_h_upload_ms = now_gh
		_h_key = h_key
		if _tex_h == null or _tex_h.get_size() != Vector2(w, h):
			var img_h := Image.create_from_data(w, h, false, Image.FORMAT_RGBA8, sim.get_texture_h())
			_tex_h = ImageTexture.create_from_image(img_h)
			for m in [_smooth_material, _smooth_solid_material, _cells_material] + _extra:
				m.set_shader_parameter("data_h", _tex_h)
		else:
			sim.sync_gpu_texture_h(_tex_h)
		_set_surface("culture_tex_on", 1.0)

	# Known-land mask (Part 2): 0 unknown, 64..255 known inward ramp.
	var kn_key: int = sim.get_texture_known_key()
	if kn_key == 0:
		if _known_key != 0:
			_set_surface("known_on", 0.0)
			_known_key = 0
	elif kn_key != _known_key or _tex_known == null or _tex_known.get_size() != Vector2(w, h):
		_known_key = kn_key
		if _tex_known == null or _tex_known.get_size() != Vector2(w, h):
			var img_kn := Image.create_from_data(w, h, false, Image.FORMAT_R8, sim.get_texture_known())
			_tex_known = ImageTexture.create_from_image(img_kn)
			for m in [_smooth_material, _smooth_solid_material, _cells_material] + _extra:
				m.set_shader_parameter("data_known", _tex_known)
		else:
			sim.sync_gpu_texture_known(_tex_known)
		_set_surface("known_on", 1.0 if _known_shown else 0.0)
	# Lakes & inland seas (Part 2): RGBAH (surface_m, salinity, log10(area_km2), presence).
	var lk_key: int = sim.get_texture_lake_key()
	if lk_key == 0:
		if _lake_key != 0:
			_set_surface("lake_on", 0.0)
			_lake_key = 0
	elif lk_key != _lake_key or _tex_lake == null or _tex_lake.get_size() != Vector2(w, h):
		_lake_key = lk_key
		if _tex_lake == null or _tex_lake.get_size() != Vector2(w, h):
			var img_lk := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, sim.get_texture_lake())
			_tex_lake = ImageTexture.create_from_image(img_lk)
			for m in [_smooth_material, _smooth_solid_material, _cells_material] + _extra:
				m.set_shader_parameter("data_lake", _tex_lake)
		else:
			sim.sync_gpu_texture_lake(_tex_lake)
		_set_surface("lake_on", 1.0)
	var params: Dictionary = state.get("params", {})
	var radius_m: float = params.get("radius_km", 6371.0) * 1000.0
	var ocean: float = params.get("ocean_level_m", 0.0)
	var relief: Dictionary = state.get("relief", {})
	var radius_changed := _radius_m != radius_m
	_radius_m = maxf(radius_m, 1000.0)
	_ocean_level_m = ocean
	_max_elev_m = float(relief.get("max_height_m", 15000.0))
	_update_tile_aabbs()
	_set_surface("ocean_level", ocean)
	_set_surface("radius_m", radius_m)
	_set_surface("exaggeration", exaggeration_now)
	if _cloud_ocean_sent != ocean or radius_changed:
		_cloud_ocean_sent = ocean
		_cloud_material.set_shader_parameter("ocean_level", ocean)
		_cloud_material.set_shader_parameter("radius_m", radius_m)
		_cloud_material.set_shader_parameter("exaggeration", exaggeration_now)
	if film_eon < 0.0:
		set_eon_shown(state.get("time_years", 0.0) / 1e6)
	_sync_marks(sim, state)


# What was made of the ground (Reimagine Part One): lava, ejecta and its own
# colour a cell, and the craters, cones and valleys finer than the cells. The
# pictures are drawn again, on a worker, when the simulation says they changed.
func _sync_marks(sim: RefCounted, state: Dictionary) -> void:
	if state.get("busy", false):
		return
	var planet := int(state.get("planet_serial", 0))
	if planet != _marks_planet:
		_drop_marks()
		_marks_planet = planet
		_marks_key = -1
		_chart_key = -1
		sim.forget_relief_chart()
		_relief_chart = null
		_set_surface("relief_chart_on", 0.0)
	_marks_from = [sim, state]
	if _marks_task >= 0:
		return  # taken up again when it is done (_finish_marks)
	var now := Time.get_ticks_msec()
	# Lava creeps and weathers while time runs: five times a second is enough to follow it.
	if not state.get("paused", false) and now - _marks_ms < 200:
		return
	var key := int(state.get("shaping", {}).get("craft_serial", 0))
	var terrain := hash([int(state.get("terrain_serial", 0)), int(sim.get_texture_lake_key())])
	var marks := key != _marks_key
	var chart := terrain != _chart_key
	if not marks and not chart:
		return
	_marks_key = key
	_chart_key = terrain
	_marks_ms = now
	var made := {}
	_marks_made = made
	# Prepare the two static images beside the first chart. Only texture
	# creation and binding need the main thread at handover.
	var need_sheet := chart and _worn_land == null
	var need_noise := chart and _paint_noise == null
	_marks_task = WorkerThreadPool.add_task(func():
		if marks:
			made["marks"] = sim.marks_image()
		if chart:
			made["faces"] = sim.relief_chart()
			if need_sheet:
				made["sheet"] = sim.worn_land_image()
			if need_noise:
				made["noise"] = SimCore.paint_noise_slices(), false, "ground marks")


func _finish_marks() -> void:
	if _marks_task < 0 or not WorkerThreadPool.is_task_completed(_marks_task):
		return
	WorkerThreadPool.wait_for_task_completion(_marks_task)
	_marks_task = -1
	if _marks_made.has("marks"):
		var image: Image = _marks_made["marks"]
		if image != null:
			if _tex_marks == null or Vector2i(_tex_marks.get_size()) != image.get_size():
				_tex_marks = ImageTexture.create_from_image(image)
				_set_surface("data_marks", _tex_marks)
			else:
				_tex_marks.update(image)
		_set_surface("marks_on", 0.0 if image == null else 1.0)
	var faces: Array = _marks_made.get("faces", [])
	if not faces.is_empty():
		if _relief_chart != null:
			for f in faces:
				_relief_chart.update_layer(f["image"], int(f["face"]))
				_relief_waters.update_layer(f["water"], int(f["face"]))
		elif faces.size() == 6:
			var layers: Array[Image] = []
			var waters: Array[Image] = []
			for f in faces:
				layers.append(f["image"])
				waters.append(f["water"])
			_relief_chart = Texture2DArray.new()
			_relief_chart.create_from_images(layers)
			_relief_waters = Texture2DArray.new()
			_relief_waters.create_from_images(waters)
			_set_surface("relief_chart", _relief_chart)
			_set_surface("relief_waters", _relief_waters)
			if _worn_land == null:
				var worn: Image = _marks_made["sheet"]
				if worn != null:
					_worn_land = ImageTexture.create_from_image(worn)
			if _paint_noise == null:
				var slices: Array[Image] = _marks_made["noise"]
				_paint_noise = ImageTexture3D.new()
				_paint_noise.create(Image.FORMAT_RGBAH, slices[0].get_width(), slices[0].get_height(), slices.size(), false, slices)
			_set_surface("paint_noise", _paint_noise)
			_set_surface("worn_land", _worn_land)
			_set_surface("relief_chart_on", 0.0 if _worn_land == null else 1.0)
		else:
			_marks_from[0].forget_relief_chart()  # a new array needs all six
			_chart_key = -1
	_marks_made = {}
	_sync_marks(_marks_from[0], _marks_from[1])  # it may have changed again meanwhile


# Waits for the pictures being drawn and drops them.
func _drop_marks() -> void:
	if _marks_task >= 0:
		WorkerThreadPool.wait_for_task_completion(_marks_task)
		_marks_task = -1
	_marks_made = {}


func marks_ready() -> bool:
	return _marks_task < 0


func _exit_tree() -> void:
	_drop_marks()
	if _season_easer != null:
		_season_easer.dispose()
		_season_easer = null


# A map view's name, the planet's layers and the society views alike.
static func overlay_name(index: int) -> String:
	if index >= SOCIETY and index < SOCIETY + SOCIETY_VIEWS.size():
		return SOCIETY_VIEWS[index - SOCIETY]
	return OVERLAYS[index] if index >= 0 and index < OVERLAYS.size() else ""


static func is_society(index: int) -> bool:
	return index >= SOCIETY and index < SOCIETY + SOCIETY_VIEWS.size()


func set_overlay(index: int) -> void:
	if index != overlay:
		_set_surface("society_map_view", -1)
	overlay = clampi(index, 0, SOCIETY + SOCIETY_VIEWS.size() - 1)
	var want_smooth := _sh_smooth_true if overlay == 0 else _sh_smooth_full
	if _smooth_material.shader != want_smooth:
		_smooth_material.shader = want_smooth
	var want_solid := _sh_solid_true if overlay == 0 else _sh_solid_full
	if _smooth_solid_material.shader != want_solid:
		_smooth_solid_material.shader = want_solid
	_set_surface("overlay", overlay)
	# Linear light: 0.03 shows as about a fifth of the day side once on screen.
	_set_surface("night_level", 0.03 if overlay == 0 else 0.3)
	if _horizon_material:
		_horizon_material.set_shader_parameter("day_night", day_night_shown if overlay == 0 else 0.0)
	_show_horizon()
	_sync_clouds()


# The air pass (air_view.gd) draws the sky and the sun close in; the dome and the far sun give way to it.
func set_air(on: float) -> void:
	_air_on = on
	_show_horizon()
	if _sun:
		_sun.visible = show_sun and on < 0.5


func _show_horizon() -> void:
	if _horizon_sky:
		# Maps have even light and no air pass. Keep the dome behind the land.
		_horizon_sky.visible = _horizon_alt_ok and (overlay != 0 or _air_on < 0.999 or _horizon_aloft)


const HORIZON_SKY_TOP := 0.076   # altitudes in globe radii
const HORIZON_SKY_LOW := 0.00024 # from here on it also stands behind the air pass, for the pixels along the horizon that are half land, half sky
const SHELL_RADIUS := 1.016       # where the cloud shell hangs from orbit (clouds.gdshader)


# The cloud shell hands over to the air pass (air_view.gd): how much of it shows, at what radius, and how
# far out the camera is. It is left undrawn when none of it shows or the camera is under it.
func set_shell_handover(share: float, radius: float, camera: float, fair: float) -> void:
	_cloud_material.set_shader_parameter("shell", radius)
	_cloud_material.set_shader_parameter("shell_share", share)
	_cloud_material.set_shader_parameter("shell_fair", fair)
	var inside := share <= 0.002 or camera <= radius
	if inside != _clouds_inside:
		_clouds_inside = inside
		for entry in _cloud_tiles:
			(entry["node"] as MeshInstance3D).visible = not inside and not bool(entry["horizon_culled"])


# The climate and weather preview shows one of its maps in place of the sky.
func showing_map() -> bool:
	return _forecast_hides_clouds


func set_horizon_altitude(alt: float) -> void:
	_horizon_alt_ok = alt < HORIZON_SKY_TOP
	_horizon_aloft = alt > HORIZON_SKY_LOW
	_show_horizon()


# Hides globe surface and cloud tiles strictly behind the planetary horizon.
func update_horizon_cull(cam_pos: Vector3) -> void:
	if _smooth_tiles.is_empty() and _cloud_tiles.is_empty():
		return
	var cam_d := cam_pos.length()
	if cam_d < 1e-4:
		return
	var cam_dir := cam_pos / cam_d
	if _cull_cam_dist > 0.0 and absf(cam_d - _cull_cam_dist) < 0.003 \
			and cam_dir.dot(_cull_cam_dir) > 0.99995 and absf(_disp_headroom - _cull_disp) < 0.002:
		return
	_cull_cam_dir = cam_dir
	_cull_cam_dist = cam_d
	_cull_disp = _disp_headroom
	var a_cam := acos(clampf(1.0 / maxf(cam_d, 1.0), 0.0, 1.0))
	var r_max := 1.0 + _disp_headroom
	var a_peak := acos(clampf(1.0 / r_max, 0.0, 1.0))
	var surf_lim := a_cam + a_peak + 0.08
	for entry in _smooth_tiles:
		var lim := surf_lim + float(entry["ang"])
		var culled := lim < PI and (entry["dir"] as Vector3).dot(cam_dir) < cos(lim)
		entry["horizon_culled"] = culled
		(entry["node"] as MeshInstance3D).visible = bool(entry["region_vis"]) and not culled
	var cloud_lim := a_cam + acos(1.0 / 1.016) + 0.08
	for entry in _cloud_tiles:
		var lim := cloud_lim + float(entry["ang"])
		var culled := lim < PI and (entry["dir"] as Vector3).dot(cam_dir) < cos(lim)
		entry["horizon_culled"] = culled
		(entry["node"] as MeshInstance3D).visible = not _clouds_inside and not culled


# Restless Ground: the plates layer's picture (SimCore.plate_map) and each
# plate's spin, so the layer can drift streaks along the plates' motion.
func set_plates(texture: Texture2D, spins: PackedVector4Array, radius_km: float) -> void:
	_set_surface("plate_map", texture)
	_set_surface("plate_spin", spins)
	_set_surface("plate_radius_km", radius_km)


# Capabilities You Can See: the knowledge layer's picture (SimCore.knowledge_map) and its
# span of years: the first, now, and the years between the front lines.
func set_knowledge(texture: Texture2D, first_years: float, now_years: float, step_years: float) -> void:
	_set_surface("knowledge_map", texture)
	_set_surface("knowledge_span", Vector3(first_years, now_years, maxf(step_years, 1.0)))


# A Ledger for a Growing World: a society view's picture (SimCore.society_map) and its colours.
func set_society(texture: Texture2D, view: int) -> void:
	_set_surface("society_map", texture)
	_set_surface("society_map_soft", texture)
	_set_surface("society_map_view", view)
	for m in [_smooth_material, _smooth_solid_material, _cells_material] + _extra:
		Palette.apply_society(m, view)


func set_hardship_map(texture: Texture2D, where: Vector3, layer: int) -> void:
	_set_surface("hardship_map", texture)
	_set_surface("hardship_focus", where)
	_set_surface("hardship_layer", layer)


# The climate and weather preview's picture (scripts/ui/weather_preview.gd); null takes it away. The cloud
# shell is put by while it shows, unless the view is of the sky as it is.
func set_forecast(texture: Texture2D, ramp := PackedColorArray(), style := 0, steps := 6.0, sea_only := false, keep_clouds := false) -> void:
	if texture != null:
		_set_surface("forecast_map", texture)
		_set_surface("forecast_ramp", ramp)
		_set_surface("forecast_style", style)
		_set_surface("forecast_steps", steps)
		_set_surface("forecast_sea_only", 1.0 if sea_only else 0.0)
	_set_surface("forecast_on", 1.0 if texture != null else 0.0)
	var hide := texture != null and not keep_clouds
	if hide != _forecast_hides_clouds:
		_forecast_hides_clouds = hide
		_sync_clouds()


func set_hardship_ripple(texture: Texture2D, where := Vector3.ZERO, change := 0.0, layer := -1) -> void:
	_set_surface("hardship_delta", texture)
	_set_surface("hardship_pulse", Vector4(where.x, where.y, where.z, change))
	_set_surface("hardship_delta_layer", layer if texture != null else -1)
	set_hardship_ripple_amount(1.0 if where != Vector3.ZERO else 0.0)


func set_hardship_ripple_amount(amount: float) -> void:
	_set_surface("hardship_delta_amount", amount)


# The air shell (clouds, ash, haze and steam) belongs to True colour; the
# data overlays and developer mode's raw cells show the ground. Hiding the
# clouds (Shift+C) keeps the ash, haze and steam: they are the events.
func _sync_clouds() -> void:
	if _clouds:
		_clouds.visible = overlay == 0 and not raw_cells and not _forecast_hides_clouds
		_cloud_material.set_shader_parameter("cloud_amount", _air_shown if show_clouds else 0.0)


func set_show_clouds(on: bool) -> void:
	show_clouds = on
	_sync_clouds()


# The sun disc (Shift+S): hiding it keeps its light on the planet.
func set_show_sun(on: bool) -> void:
	show_sun = on
	if _sun:
		_sun.visible = on


# The sky from the core's SkyReading: the clear air's optical depth for the
# light on the surface, the rim's colour and strength, and the sun's look.
# Haze whitens and thickens the rim, ash browns it, thick air reddens it, and
# ice makes it brighter and whiter (light bounces between ice and air).
func set_sky(sky: Dictionary) -> void:
	_tau_air = sky.get("tau_air", Vector3(0.131, 0.199, 0.354))
	_lay_tau()
	var haze: float = sky.get("mean_haze", 0.0)
	var ash: float = sky.get("mean_ash", 0.0)
	var ice: float = sky.get("ice_share", 0.0)
	var column: float = sky.get("air_column", 1.0)
	var vapour: float = sky.get("vapour_column", 1.0)
	var light: Vector3 = sky.get("light", Vector3.ONE)
	var tint := Color(0.35, 0.62, 1.0)
	# Thick air: the long limb path loses its blue first.
	tint = tint.lerp(Color(0.95, 0.70, 0.42), clampf(log(maxf(column, 1.0)) / log(8.0), 0.0, 1.0) * 0.8)
	tint = tint.lerp(Color(0.92, 0.94, 0.97), clampf((vapour - 1.0) / 6.0, 0.0, 1.0) * 0.45)
	tint = tint.lerp(Color(0.97, 0.90, 0.74), 1.0 - exp(-2.6 * haze))
	tint = tint.lerp(Color(0.56, 0.46, 0.38), 1.0 - exp(-12.0 * ash))
	tint = tint.lerp(Color(0.86, 0.93, 1.0), clampf(ice * 1.3, 0.0, 1.0) * 0.6)
	var strength := 0.6 * (0.75 + 0.25 * sqrt(clampf(column, 0.2, 9.0))) * (1.0 + 1.6 * (1.0 - exp(-2.0 * haze))) \
		* (1.0 + 0.5 * clampf(ice, 0.0, 1.0)) * (1.0 + 0.25 * clampf(vapour - 1.0, 0.0, 3.0))
	var thickness := clampf(1.0 - exp(-2.5 * haze) + 0.15 * log(maxf(column, 1.0)), 0.0, 1.0)
	_atmo_material.set_shader_parameter("tint", tint)
	_atmo_strength = strength
	_atmo_material.set_shader_parameter("strength", strength * _air_shown)
	_atmo_material.set_shader_parameter("thickness", thickness)
	if _horizon_material != null:
		_horizon_material.set_shader_parameter("tint", tint)
		_horizon_material.set_shader_parameter("strength", strength)
		_horizon_material.set_shader_parameter("thickness", thickness)
	# The sun's own look follows the light the surface gets (a logged
	# distortion: seen from space its disc would not change).
	var peak := maxf(maxf(light.x, light.y), maxf(light.z, 1e-3))
	var colour := Color(1.0, 0.93, 0.78) * Color(light.x / peak, light.y / peak, light.z / peak)
	_sun_material.set_shader_parameter("colour", colour)
	_sun_material.set_shader_parameter("brightness", clampf(0.35 + 0.65 * light.y, 0.3, 1.0))


# The air before there was oxygen in it: a tawny haze, and iron in the sea (the age of life's film; 0 in play).
func set_early_air(amount: float) -> void:
	if amount == _early_air:
		return
	_early_air = amount
	RenderingServer.global_shader_parameter_set("u_early_air", amount)
	_lay_tau()


func _lay_tau() -> void:
	var tau := _tau_air + Vector3(0.05, 0.17, 0.46) * _early_air
	_set_surface("tau_air", tau)
	_cloud_material.set_shader_parameter("tau_air", tau)


# Where lava glows: each as {direction, shown, reach_km}.
func set_lava(sites: Array) -> void:
	var packed := PackedVector4Array()
	packed.resize(MAX_LAVA)
	var reach := PackedFloat32Array()
	reach.resize(MAX_LAVA)
	reach.fill(0.04)
	var n := mini(sites.size(), MAX_LAVA)
	for i in n:
		var d: Vector3 = sites[i]["direction"]
		packed[i] = Vector4(d.x, d.y, d.z, float(sites[i]["shown"]))
		reach[i] = maxf(float(sites[i]["reach_km"]) * 1000.0 / _radius_m, 1e-4)
	for m in [_smooth_material, _smooth_solid_material, _cells_material, _cloud_material] + _extra:
		m.set_shader_parameter("lava_sites", packed)
		m.set_shader_parameter("lava_reach", reach)
		m.set_shader_parameter("lava_count", n)


# The planet's rock molten by a giant impact: where it struck, and how much (0 to 1).
func set_molten(direction: Vector3, amount: float) -> void:
	_set_surface("molten_dir", direction)
	_set_surface("molten", amount)


# A comet's shock ring: where, how far out (radians) and how bright; 0 hides it.
func set_shock(direction: Vector3, radius: float, alpha: float) -> void:
	_set_surface("shock_dir", direction.normalized())
	_set_surface("shock_radius", radius)
	_set_surface("shock_alpha", alpha)


# --- The planet's formation (scripts/opening/formation_film.gd) -------------------------

# Lays another surface over the globe's tiles: the magma ocean, which reads the same heights and lakes.
func cover(m: ShaderMaterial) -> void:
	for key in ["data_a", "data_lake", "lake_on", "tex_width", "ocean_level", "radius_m", "exaggeration"]:
		var v = _smooth_solid_material.get_shader_parameter(key)
		if v != null:
			m.set_shader_parameter(key, v)
	for entry in _smooth_tiles:
		(entry["node"] as MeshInstance3D).material_overlay = m


func uncover() -> void:
	for entry in _smooth_tiles:
		(entry["node"] as MeshInstance3D).material_overlay = null


# How much of the air and its clouds show: 1 in play, less while the planet is still bare.
func set_sky_shown(amount: float) -> void:
	_air_shown = amount
	_atmo_material.set_shader_parameter("strength", _atmo_strength * amount)
	_sync_clouds()


var _sun_sent := Vector3.INF
var _tau_air := Vector3(0.131, 0.199, 0.354)
var _early_air := 0.0
var _dn_sent := -1.0
var _season_sent := -999.0
var _reduced_sent := -1
var _map_light_sent := Vector3.INF


func set_sun(direction: Vector3, day_night: float) -> void:
	var d := direction.normalized()
	var sun_changed := d.distance_squared_to(_sun_sent) > 1e-10
	var dn_changed := absf(day_night - _dn_sent) > 1e-5
	if not sun_changed and not dn_changed:
		return
	if sun_changed:
		_sun_sent = d
		_set_surface("sun_dir", d)
		_cloud_material.set_shader_parameter("sun_dir", d)
		_atmo_material.set_shader_parameter("sun_dir", d)
		if _horizon_material != null:
			_horizon_material.set_shader_parameter("sun_dir", d)
		_sun_material.set_shader_parameter("sun_dir", d)
		sun_dir_shown = d
	if dn_changed:
		_dn_sent = day_night
		_set_surface("day_night", day_night)
		_cloud_material.set_shader_parameter("day_night", day_night)
		_atmo_material.set_shader_parameter("day_night", day_night)
		if _horizon_material != null and overlay == 0:
			_horizon_material.set_shader_parameter("day_night", day_night)
		day_night_shown = day_night


# The living planet's motion: flow_time (seconds) carries clouds and current
# streaks, season_cos sweeps ice and snow through the illustrative year, and
# reduced motion holds the clouds and streaks still.
func set_motion(flow_time: float, season: float, reduced: bool) -> void:
	season_cos = season
	var season_changed := absf(season - _season_sent) > 1e-5
	for m in [_smooth_material, _smooth_solid_material, _cells_material, _cloud_material] + _extra:
		m.set_shader_parameter("flow_time", flow_time)
		if season_changed:
			m.set_shader_parameter("season_cos", season)
	if season_changed:
		_season_sent = season
	var red_i := 1 if reduced else 0
	if red_i != _reduced_sent:
		_reduced_sent = red_i
		_set_surface("current_shimmer", 0.0 if reduced else 1.0)
		_cloud_material.set_shader_parameter("drift", 0.0 if reduced else 1.0)
	_sun_material.set_shader_parameter("pulse", 0.5 + 0.5 * sin(flow_time * 0.7))


# The ripple: remember the rainfall before a change...
func capture_ripple_base() -> void:
	if _sim == null or _tex_size.y <= 0:
		return
	_img_c = Image.create_from_data(_tex_size.x, _tex_size.y, false, Image.FORMAT_RGBAH, _sim.get_texture_c())
	_ripple_base = _img_c.duplicate()
	var tex := ImageTexture.create_from_image(_ripple_base)
	for m in [_smooth_material, _smooth_solid_material, _cells_material]:
		m.set_shader_parameter("ripple_base", tex)


# ...and after it, light up where the rain shifted for a few seconds. Returns
# whether the rain moved noticeably anywhere (a sample of the cells).
func show_ripple() -> bool:
	if _sim != null and _tex_size.y > 0:
		_img_c = Image.create_from_data(_tex_size.x, _tex_size.y, false, Image.FORMAT_RGBAH, _sim.get_texture_c())
	if _ripple_base == null or _img_c == null or _ripple_base.get_size() != _img_c.get_size():
		return false
	_ripple_until = Time.get_ticks_msec() + RIPPLE_MS
	var size := _img_c.get_size()
	var moved := 0
	var samples := 0
	var rng := RandomNumberGenerator.new()
	rng.seed = 7
	for i in 3000:
		var x := rng.randi_range(0, size.x - 1)
		var y := rng.randi_range(0, size.y - 1)
		var a := _ripple_base.get_pixel(x, y).b
		var b := _img_c.get_pixel(x, y).b
		if a <= 0.0 and b <= 0.0:
			continue
		samples += 1
		var r := (b + 40.0) / (a + 40.0)
		if r > 1.25 or r < 0.8:
			moved += 1
	return samples > 0 and moved >= 3


# The data textures, for views that draw the same data (the mini maps).
func data_textures() -> Dictionary:
	if _tex_a == null:
		return {}
	return {"a": _tex_a, "b": _tex_b, "c": _tex_c, "d": _tex_d, "e": _tex_e, "f": _tex_f, "width": _tex_size.x}


# The planet's age shown (million years): life shows where it had arrived by
# then. The journey through the ages moves it; otherwise it follows the clock.
func set_eon_shown(myr: float) -> void:
	eon_myr = myr
	_set_surface("eon_myr", myr)


func set_film_eon(myr: float) -> void:
	film_eon = myr
	if myr >= 0.0:
		set_eon_shown(myr)


# The age of life (scripts/life): plants stand only where and as far as they have grown by the age
# shown, over so many million years (0: all grown, as in Part 2).
func set_life_growth(myr: float) -> void:
	_set_surface("life_grow", myr)


# How much of the hard age lies over the world (its texture is `hard_age`).
func set_hard_age(amount: float) -> void:
	if amount != _hard_age:
		_hard_age = amount
		_set_surface("hard_age_shown", amount)


# Whether the land the people do not know is veiled. The ages before them have no such veil.
func set_known_shown(on: bool) -> void:
	if on and not _known_shown and _known_key != 0:
		# The world the ages showed closes in to what its first people know of it.
		_veil = 0.0
		create_tween().tween_method(func(v: float):
			_veil = v
			set_region_view(_region_look.x, _region_look.y), 0.0, 1.0, 0.5 if UiMotion.reduced() else 3.5)
	_known_shown = on
	_set_surface("known_on", 1.0 if on and _known_key != 0 else 0.0)
	set_open_world(_open_world)


func set_open_world(on: bool) -> void:
	_open_world = on
	_set_surface("open_world", 1.0 if on or not _known_shown else 0.0)


# The land the species knows: its centre and reach (radians). `cut` gives
# the known land to the detailed patch; `ring` marks it from afar (set_region_view
# then follows the camera).
func set_region(direction: Vector3, angle: float, cut: bool, ring: float) -> void:
	_region_dir = direction.normalized()
	_region_angle = angle
	_region_cut = cut
	_set_surface("region_dir", _region_dir)
	_set_surface("region_angle", angle)
	_set_surface("region_cut", 1.0 if cut else 0.0)
	_set_surface("region_ring", ring)
	_apply_region_tiles()


# One Continuous Zoom: how much the land beyond the known lies under the haze
# (0 from orbit, 1 low over the land), and how strongly the ring marks the known
# land (the other way about), from the camera's distance each frame.
func set_region_view(dim: float, ring: float) -> void:
	_region_look = Vector2(dim, ring)
	_set_surface("region_dim", dim * _veil)
	_set_surface("region_ring", ring * _veil)


# How far that haze washes out what lies at a place, 0..1 (region_haze, globe_common.gdshaderinc).
func haze_at(dir: Vector3) -> float:
	if _open_world or not _known_shown or _known_key == 0:
		return 0.0
	# The surface blends the known from cell to cell: so do a few samples about half a cell away.
	var f := RegionView.frame_at(dir)
	var known: float = _sim.known_detail_at(dir)
	for i in 6:
		known += _sim.known_detail_at(((f[0] as Vector3) + ((f[2] as Vector3) * cos(i * TAU / 6.0) + (f[1] as Vector3) * sin(i * TAU / 6.0)) * 0.010).normalized())
	return (1.0 - smoothstep(0.08, 0.48, known / 7.0)) * 0.5 * _region_look.x * _veil


func set_tile_cover(img: Image, active: bool) -> void:
	_tile_cover_on = active and img != null
	if img != null:
		_tile_cover_bytes = img.get_data()
		if _tile_cover_tex == null or _tile_cover_tex.get_size() != Vector2(img.get_size()):
			_tile_cover_tex = ImageTexture.create_from_image(img)
			_set_surface("tile_cover", _tile_cover_tex)
		else:
			_tile_cover_tex.update(img)
	_set_surface("tile_cover_on", 1.0 if _tile_cover_on else 0.0)
	_apply_region_tiles()


static func _cube_face_uv(up_godot: Vector3) -> Array:
	var c := Vector3(up_godot.x, -up_godot.z, up_godot.y).normalized()
	var ax := absf(c.x)
	var ay := absf(c.y)
	var az := absf(c.z)
	var face := 0
	var a := 0.0
	var b := 0.0
	if ax >= ay and ax >= az:
		if c.x >= 0.0:
			face = 0; a = c.y / ax; b = c.z / ax
		else:
			face = 1; a = -c.y / ax; b = c.z / ax
	elif ay >= ax and ay >= az:
		if c.y >= 0.0:
			face = 2; a = -c.x / ay; b = c.z / ay
		else:
			face = 3; a = c.x / ay; b = c.z / ay
	else:
		if c.z >= 0.0:
			face = 4; a = c.x / az; b = c.y / az
		else:
			face = 5; a = c.x / az; b = -c.y / az
	return [face, clampf(atan(a) * 1.273239545, -1.0, 1.0), clampf(atan(b) * 1.273239545, -1.0, 1.0)]


func set_shadow_altitude(altitude: float) -> void:
	# Globe tiles need not cast shadows at orbital altitude or while RegionView covers near terrain.
	var want := altitude < 0.42 and not _region_cut
	if want == _globe_tile_shadows:
		return
	_globe_tile_shadows = want
	var mode := GeometryInstance3D.SHADOW_CASTING_SETTING_ON if want else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	for entry in _smooth_tiles:
		(entry["node"] as MeshInstance3D).cast_shadow = mode


func _apply_region_tiles() -> void:
	if _tile_cover_on and _tile_cover_bytes.size() == 384 * 64:
		if not _region_cut:
			for entry in _smooth_tiles:
				var land: MeshInstance3D = entry["node"]
				entry["region_vis"] = true
				land.visible = not bool(entry["horizon_culled"])
				land.material_override = _smooth_solid_material
			return
		for entry in _smooth_tiles:
			var land: MeshInstance3D = entry["node"]
			var indices: PackedInt32Array = entry.get("cover", PackedInt32Array())
			var any_cov := false
			var all_int := not indices.is_empty()
			for idx in indices:
				var byte_val: int = _tile_cover_bytes[idx]
				if byte_val >= 128:
					any_cov = true
				if byte_val < 200:
					all_int = false
			if not any_cov:
				entry["region_vis"] = true
				land.visible = not bool(entry["horizon_culled"])
				land.material_override = _smooth_solid_material
			elif all_int:
				entry["region_vis"] = false
				land.visible = false
			else:
				entry["region_vis"] = true
				land.visible = not bool(entry["horizon_culled"])
				land.material_override = _smooth_material
		return
	if not _region_cut or _region_angle <= 0.0:
		for entry in _smooth_tiles:
			var land: MeshInstance3D = entry["node"]
			entry["region_vis"] = true
			land.visible = not bool(entry["horizon_culled"])
			land.material_override = _smooth_solid_material
		return
	var inner_lim := _region_angle * 0.925
	var outer_lim := _region_angle * 1.015
	for entry in _smooth_tiles:
		var land: MeshInstance3D = entry["node"]
		var d: float = _region_dir.angle_to(entry["dir"])
		var ang: float = entry["ang"]
		if d + ang < inner_lim:
			entry["region_vis"] = false
			land.visible = false
		elif d - ang > outer_lim:
			entry["region_vis"] = true
			land.visible = not bool(entry["horizon_culled"])
			land.material_override = _smooth_solid_material
		else:
			entry["region_vis"] = true
			land.visible = not bool(entry["horizon_culled"])
			land.material_override = _smooth_material


func _update_tile_aabbs() -> void:
	var max_abs_h := maxf(absf(_max_elev_m), absf(_ocean_level_m))
	var want := clampf(exaggeration_now * max_abs_h / _radius_m + 0.015, 0.02, 0.35)
	if absf(want - _disp_headroom) <= 0.004:
		return
	_disp_headroom = want
	for entry in _smooth_tiles:
		var land: MeshInstance3D = entry["node"]
		land.custom_aabb = (entry["base_aabb"] as AABB).grow(want)


# The relief's vertical exaggeration: 30 times from orbit, less close up.
func set_exaggeration(x: float) -> void:
	exaggeration_now = x
	_set_surface("exaggeration", x)
	_cloud_material.set_shader_parameter("exaggeration", x)  # the shell is lifted over the relief
	_update_tile_aabbs()


var _near := 0.0
var _comparing := 0.0


# The storms the cloud shell draws (weather_view.gd; sky_storms.gdshaderinc), and their lightning.
func set_storm_tables(rows: Texture2D, index: Texture2D) -> void:
	_cloud_material.set_shader_parameter("storm_rows", rows)
	_cloud_material.set_shader_parameter("storm_index", index)


func set_storm_count(count: int) -> void:
	_cloud_material.set_shader_parameter("storm_count", count)


func set_strokes(at: PackedVector4Array, size: PackedVector4Array, count: int) -> void:
	if count > 0:
		_cloud_material.set_shader_parameter("stroke_at", at)
		_cloud_material.set_shader_parameter("stroke_size", size)
	_cloud_material.set_shader_parameter("stroke_count", count)


func set_calm_glow(amount: float) -> void:
	_cloud_material.set_shader_parameter("calm_glow", amount)


func set_sky_detail(detail: float) -> void:
	_cloud_material.set_shader_parameter("sky_detail", detail)


# Close to the ground (0 to 1): the clouds thin and gain fine detail.
func set_near(amount: float) -> void:
	_near = amount
	_thin_clouds()
	# Sprint 12: the close-up detail noise is the clouds' costliest; the graphics preset scales it.
	_cloud_material.set_shader_parameter("near_detail", amount * float(GraphicsQuality.value("cloud_detail")))


# While a forecast is held (0 to 1) the clouds give way, so both ends of the transfer show their land.
func set_comparing(amount: float) -> void:
	if _comparing != amount:
		_comparing = amount
		_thin_clouds()


func _thin_clouds() -> void:
	# Sprint 10: thinner close up, so the land reads. From higher up the shader lets the cloud be solid.
	_cloud_material.set_shader_parameter("near_thin", lerpf(0.82, 0.15, _near))
	_cloud_material.set_shader_parameter("held_thin", lerpf(1.0, 0.2, _comparing))


# A small ring at the place the pointer is over on a mini map; ZERO hides it.
func set_probe(direction: Vector3) -> void:
	_set_surface("probe_on", 0.0 if direction == Vector3.ZERO else 1.0)
	if direction != Vector3.ZERO:
		_set_surface("probe_dir", direction.normalized())


func set_map_light(direction: Vector3) -> void:
	var d := direction.normalized()
	if d.distance_squared_to(_map_light_sent) <= 1e-10:
		return
	_map_light_sent = d
	_set_surface("map_light", d)


var _marks_sent: Array[Vector4] = []
var _mark_colors_sent: Array[Vector4] = []
var _marks_count_sent := 0


# Rings on the land (sprint 6): [{direction, angle (radians), color}], at most
# 12. Set only when they change; the shader makes them breathe.
func set_marks(marks: Array) -> void:
	if marks.is_empty() and _marks_count_sent == 0:
		return
	var dirs: Array[Vector4] = []
	var colors: Array[Vector4] = []
	for m in marks.slice(0, 12):
		var d: Vector3 = (m["direction"] as Vector3).normalized()
		var c: Color = m["color"]
		dirs.append(Vector4(d.x, d.y, d.z, m["angle"]))
		colors.append(Vector4(c.r, c.g, c.b, c.a))
	while dirs.size() < 12:
		dirs.append(Vector4.ZERO)
		colors.append(Vector4.ZERO)
	var cnt := mini(marks.size(), 12)
	if cnt == _marks_count_sent and dirs == _marks_sent and colors == _mark_colors_sent:
		return
	_marks_count_sent = cnt
	_marks_sent = dirs
	_mark_colors_sent = colors
	_set_surface("marks", dirs)
	_set_surface("mark_colors", colors)
	_set_surface("mark_count", cnt)


func set_cursor(direction: Vector3, angle: float) -> void:
	_set_surface("cursor_dir", direction.normalized())
	_set_surface("cursor_angle", angle)


func set_cursor_state(refused: bool, limited: bool) -> void:
	_set_surface("cursor_color", Color(1.0, 0.26, 0.22) if refused else (Color(1.0, 0.62, 0.2) if limited else Color.WHITE))


func set_selected(cell: int) -> void:
	_set_surface("selected_cell", cell)


# Marks where first life appeared (a unit direction), with a ring of about
# radius_km; radius_km 0 hides it.
func set_life_marker(direction: Vector3, radius_km: float, planet_radius_km: float, color := Palette.LIFE_RING) -> void:
	_set_surface("life_dir", direction.normalized())
	_set_surface("life_ring", color)
	_set_surface("life_marker", radius_km / maxf(planet_radius_km, 1.0))
	_life_marker_on = radius_km > 0.0


var _ripple_active := false
var _clouds_shown := 1.0   # clouds.gdshader's cover_shown as it was last set
var _snow_behind := 0.0    # and u_snow_behind


# How far the sky and the snow have gone over to the season's (SimCore::ease_seasons).
func _show_seasons() -> void:
	var use_rd := _season_easer != null and _season_easer.is_active()
	var clouds: float = _season_easer.clouds_shown() if use_rd else (_sim.clouds_shown() if _sim != null else 1.0)
	if clouds != _clouds_shown:
		_clouds_shown = clouds
		_cloud_material.set_shader_parameter("cover_shown", clouds)
	var behind: float = 1.0 - (_season_easer.snow_shown() if use_rd else (_sim.snow_shown() if _sim != null else 1.0))
	if behind != _snow_behind:
		_snow_behind = behind
		RenderingServer.global_shader_parameter_set("u_snow_behind", behind)


func _process(_delta: float) -> void:
	_finish_marks()
	_show_seasons()
	var left := _ripple_until - Time.get_ticks_msec()
	if left > 0:
		_ripple_active = true
		_set_surface("ripple", clampf(left / 1500.0, 0.0, 1.0))
	elif _ripple_active:
		_ripple_active = false
		_set_surface("ripple", 0.0)
	if _life_marker_on:
		_set_surface("life_pulse", fmod(Time.get_ticks_msec() / 2400.0, 1.0))
