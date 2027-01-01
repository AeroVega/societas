// The close-up regional terrain patch's body, shared by region.gdshader (the
// full ground) and region_plain.gdshader (the Low preset: PLAIN_GROUND).

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/planet_surface.gdshaderinc"
uniform bool aerial_detail = false;
#include "res://assets/shaders/canopy.gdshaderinc"
#include "res://assets/shaders/land_paint.gdshaderinc"
#include "res://assets/shaders/river_water.gdshaderinc"
#include "res://assets/shaders/surface_detail.gdshaderinc"
#include "res://assets/shaders/lake_paint.gdshaderinc"
#include "res://assets/shaders/shore_paint.gdshaderinc"
#define WONDER_NEAR
#include "res://assets/shaders/wonders.gdshaderinc"

uniform float tree_density[16];
uniform float mesh_exaggeration;
const float PAINT_FROM_KM = 9.0;
const float PAINT_FULL_KM = 46.0;
const float CHART_FROM_KM = 130.0;
const float CHART_FULL_KM = 340.0;
uniform vec2 forest_handoff_km = vec2(136.0, 200.0);
uniform vec2 boulder_handoff_km = vec2(157.0, 233.0);

varying vec4 v_pack_a;     // elev, smooth_elev, temp, precip
varying vec4 v_pack_b;     // ice, wind_u, wind_v, annual_t
varying vec4 v_pack_c;     // annual_rain, season_ice, pop_density, night lights
#define v_elev v_pack_a.x
#define v_smooth v_pack_a.y
#define v_temp v_pack_a.z
#define v_precip v_pack_a.w
#define v_ice v_pack_b.x
#define v_wind_u v_pack_b.y
#define v_wind_v v_pack_b.z
#define v_annual_t v_pack_b.w
#define v_rain v_pack_c.x
#define v_season v_pack_c.y
#define v_pop_density v_pack_c.z
#define v_lights v_pack_c.w
// (the river's local km and the current share one varying: the shader is at the 32-varying limit)
varying vec4 v_rc;
#define v_river_km v_rc.xy
#define v_current v_rc.zw
varying vec4 v_air;
#ifdef TRUE_COLOUR_ONLY
varying vec4 v_known4;     // known land, then the ground's marks (ground_marks): lava, how fresh, ejecta
#define v_known v_known4.x
#define v_marks vec4(v_known4.yzw, v_temp)
#else
varying vec4 v_biome4;
#define v_biome v_biome4.xyz
#define v_known v_biome4.w
#ifdef PLAIN_GROUND
varying vec4 v_marks;      // (the full ground's data views have no varying to spare, and do not show them)
#endif
#endif
varying vec4 v_life4;
#define v_life v_life4.xyz
// km from a lake's waterline, above 0 in the water; below -14 the share of dry salt pan (lake_edge_value)
#define v_lake_edge v_life4.w
instance uniform int tile_face = -1;
instance uniform vec3 tile_anchor;  // planet-space point VERTEX is relative to (RegionView: terrain_tile_anchor)
instance uniform vec3 tile_morph = vec3(0.0);  // CDLOD geomorph: x=near, y=far, z=4-bit finer-neighbor edge mask
varying vec4 v_society;
varying vec4 v_stain;
#ifndef PLAIN_GROUND
varying vec4 v_ground0;    // A Richer Landscape: the ground kinds of the three cells, blended (kinds 0-3)
varying vec4 v_ground1;    // kinds 4-7
varying vec4 v_ground2;    // kinds 8-10, volcanic influence
#endif
uniform sampler2D people_look : source_color, filter_nearest, repeat_disable;  // people_look.gd: bands of 10 rows (wall, roof, ..., style)
uniform float people_on = 0.0;
varying flat vec3 v_districts;
// (w: the ground's east metres for surface_detail, and v_normal.w its north metres: the mesh's UV,
// worked out in doubles per tile; two spare components, the shader is at the varying limit)
varying vec4 v_misc;      // tree density, herding camps (texture G), slope (m per km)
#define v_tree_density v_misc.x
#define v_herds v_misc.y
varying vec4 v_normal;
varying vec4 v_sphere;     // the place, and in w the ice of its sea: the sea cells' alone, at this season
#define sphere_dir v_sphere.xyz
#ifndef NO_REGION_CUT
uniform float tiles_in = 1.0;   // the tiles dissolve in over the globe's own surface, which paints snow, lakes and fields more plainly
#endif

#include "res://assets/shaders/farmland.gdshaderinc"

uniform vec3 approach[16];
uniform int approach_count = 0;
uniform vec4 bridge_deck;
uniform vec3 bridge_start;

// Measure in the tangent plane at each segment. Painted into the actual
// triangles, so the track follows the bank even through an LOD change.
float distance_to_track(vec3 up) {
	float best = 1.0;
	for (int i = 1; i < approach_count; ++i) {
		vec3 a = approach[i - 1];
		vec3 ab = approach[i] - a;
		vec3 v = up - a;
		vec3 d = v - ab * clamp(dot(v, ab) / max(dot(ab, ab), 1e-16), 0.0, 1.0);
		best = min(best, dot(d, d));
	}
	return sqrt(best) * radius_m;
}

void vertex() {
	vec4 a = vec4(0.0), b = vec4(0.0), c = vec4(0.0), d = vec4(0.0), e = vec4(0.0);
#ifndef TRUE_COLOUR_ONLY
	vec3 biome = vec3(0.0);
#endif
	vec3 life = vec3(0.0);
	vec4 soc = vec4(0.0);
	vec4 stain = vec4(0.0);
	v_districts = CUSTOM0.xyz;
	vec4 made = vec4(0.0);
	float pop_d = 0.0, lit = 0.0, herds = 0.0, trees = 0.0, slope = 0.0, kn = 0.0;
	vec3 sea_cells = vec3(0.0);  // weight, and weighted ice and its yearly range
	vec4 g0 = vec4(0.0), g1 = vec4(0.0), g2 = vec4(0.0);
	for (int i = 0; i < 3; i++) {
		int id = int(CUSTOM0[i] + 0.5);
		float w = CUSTOM1[i];
		vec4 ai = fetch_a(id);
		vec4 bi = fetch_b(id);
#ifdef TRUE_COLOUR_ONLY
		bool deep_sea = ai.r < ocean_level - 50.0;
		vec4 ci = deep_sea ? vec4(0.0) : fetch_c(id);
#else
		vec4 ci = fetch_c(id);
#endif
		a += w * ai;
		b += w * bi;
		// Blending all three cells would lay the land's snow on the water as sea ice, its edge
		// saw-toothed along the cells.
		if (ai.r <= ocean_level) {
			sea_cells += w * vec3(1.0, ai.a, fetch_d(id).a);
		}
		c += w * ci;
		kn += known_on > 0.0 ? w * fetch_known(id) : 0.0;
		made += w * fetch_marks(id);
		slope += w * length(ci.rg);
#ifndef PLAIN_GROUND
#ifdef TRUE_COLOUR_ONLY
		if (!deep_sea && ground_on > 0.0) {
			ground_weights(id, w, g0, g1, g2);
		}
#else
		if (ground_on > 0.0) {
			ground_weights(id, w, g0, g1, g2);
		}
#endif
#endif
#ifdef TRUE_COLOUR_ONLY
		if (ai.r < ocean_level + 50.0 || abs(season_cos) + u_snow_behind > 0.0001) {
			d += w * fetch_d(id);
		}
		if (air_tex_on > 0.0) {
			e += w * fetch_e(id);
		}
#else
		d += w * fetch_d(id);
		e += w * fetch_e(id);
#endif
		life += w * life_of(id);
#ifdef TRUE_COLOUR_ONLY
		if (!deep_sea && society_on > 0.0) {
			float hi;
			soc += w * fetch_g_and_herds(id, hi);
			herds += w * hi;
		} else {
			soc += w * vec4(1.0, 0.0, 1.0, 0.0);
		}
		if (!deep_sea) {
			trees += w * tree_density[clamp(int(bi.r + 0.5), 0, 15)];
		}
		if (!deep_sea && culture_tex_on > 0.0) {
			vec4 h_tex = fetch_h(id);
			pop_d += w * h_tex.b;
			lit += w * h_tex.g;
			float flags = round(h_tex.a * 255.0);
			int mark = int(flags) >> 4;
			if (mark > 0) stain += w * vec4(weathering(mark), 1.0);
		}
#else
		if (society_on > 0.0) {
			float hi;
			soc += w * fetch_g_and_herds(id, hi);
			herds += w * hi;
		} else {
			soc += w * vec4(1.0, 0.0, 1.0, 0.0);
		}
		biome += w * biome_colour(bi.r);
		trees += w * tree_density[clamp(int(bi.r + 0.5), 0, 15)];
		if (culture_tex_on > 0.0) {
			vec4 h_tex = fetch_h(id);
			pop_d += w * h_tex.b;
			lit += w * h_tex.g;
			float flags = round(h_tex.a * 255.0);
            int mark = int(flags) >> 4;
            if (mark > 0) stain += w * vec4(weathering(mark), 1.0);
		}
#endif
	}
	float h = CUSTOM0.w;
	sphere_dir = normalize(VERTEX + tile_anchor);
	vec2 sea_ice = sea_cells.x > 0.0 ? sea_cells.yz / sea_cells.x : vec2(a.a, d.a);
	v_sphere.w = season_ice(sea_ice.x, sea_ice.y, sphere_dir);
	vec3 morphed_n = NORMAL;
	if (tile_morph.y > tile_morph.x && (abs(CUSTOM2.x) + abs(CUSTOM2.y) > 0.0)) {
		int v_edge = int(round(COLOR.a * 15.0));
		int f_mask = int(round(tile_morph.z));
		if ((v_edge & f_mask) == 0) {
			float d_cam = distance(MAIN_CAM_INV_VIEW_MATRIX[3].xyz, VERTEX + MODEL_MATRIX[3].xyz);
			float morph = clamp((d_cam - tile_morph.x) / (tile_morph.y - tile_morph.x), 0.0, 1.0);
			if (morph > 0.001) {
				VERTEX += sphere_dir * (CUSTOM2.x * morph * (4.0 / radius_m));
				h += CUSTOM2.y * morph;
				morphed_n = normalize(mix(NORMAL, COLOR.rgb * 2.0 - 1.0, morph));
			}
		}
	}
	float raw_h = h;
	v_river_km = rivers_on ? river_local(sphere_dir) : vec2(0.0);
	// At close range the mesh already has the exact displaced positions, as
	// offsets from the tile's anchor. Add the anchor less the floating origin
	// (both small) before rotating into view. Combining the two transforms
	// first loses sub-metre detail as the camera turns.
	if (exaggeration != mesh_exaggeration) {
		// (from the mesh's own surface: beside a shore and under a lake CUSTOM0.w is the painted height, not the ground's)
		float raised = length(VERTEX + tile_anchor) - 1.0;
		VERTEX = sphere_dir * (1.0 + raised * exaggeration / mesh_exaggeration) - tile_anchor;
	}
	// Water casts no shadow: in the sun's own view (which has no perspective) it lies well under its surface,
	// or the flat sea would be striped with its own shade.
	if (PROJECTION_MATRIX[3][3] > 0.5 && (h <= ocean_level || CUSTOM1.w > 0.0)) VERTEX -= sphere_dir * (60.0 / radius_m);
	VERTEX += MODEL_MATRIX[3].xyz;
#ifndef NO_REGION_CUT
	// (coming in over the globe's own surface: clear of its hills, and under the clouds; but not in the sun's own
	// view, or the raised tiles would shade the land they come in over)
	if (tiles_in < 1.0 && PROJECTION_MATRIX[3][3] < 0.5) VERTEX += normalize(CAMERA_POSITION_WORLD - VERTEX) * 0.005;
#endif
	MODELVIEW_MATRIX = VIEW_MATRIX;
	v_elev = raw_h;
	v_smooth = a.r;
#ifndef TRUE_COLOUR_ONLY
	v_temp = a.g;
	v_precip = a.b;
#else
	v_temp = made.w;  // the true-colour ground has no use for the temperature
	v_precip = 0.0;
#endif
#if defined(PLAIN_GROUND) && !defined(TRUE_COLOUR_ONLY)
	v_marks = made;
#endif
	v_ice = a.a;
	v_wind_u = b.g;
	v_wind_v = b.b;
	v_annual_t = b.a;
	v_rain = c.b;
	v_current = d.gb;
	v_season = d.a;
	v_air = e;
#ifndef TRUE_COLOUR_ONLY
	v_biome = biome;
#endif
	v_known = kn;
#ifdef TRUE_COLOUR_ONLY
	v_known4.yzw = made.xyz;
#endif
	v_life4 = vec4(life, CUSTOM1.w);
	v_society = soc;
	v_stain = stain;
	v_pop_density = pop_d;
	v_lights = lit;
#ifndef PLAIN_GROUND
	v_ground0 = g0;
	v_ground1 = g1;
	v_ground2 = g2;
#endif
	v_misc = vec4(trees, herds, slope, UV.x);
	v_normal = vec4(morphed_n, UV.y);
}

varying float aerial_blend;

void fragment() {
	aerial_blend = 0.0;
	vec3 up = normalize(sphere_dir);
	vec3 life_here = life_front(v_life, up);
	// Terrain streams over all land whether or not it is known; v_known only washes unknown land.
#ifndef NO_REGION_CUT
	if (known_on <= 0.0 && open_world <= 0.0 && angle_to(up, region_dir) >= region_edge(up)) discard;
	if (tiles_in < 1.0 && fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715)))) >= tiles_in) discard;
#endif

	float above = v_elev - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	float ice = season_ice(v_ice, v_season, up);
	float season_pack = max(v_sphere.w, 0.0);
	if (land < 1.0) {
		// The sea's ice, its edge broken as the globe breaks it.
		float sea_ice = v_sphere.w;
		if (sea_ice > 0.02 && sea_ice < 0.98) {
			sea_ice = smoothstep(0.32, 0.68, sea_ice + (0.36 * edge_wander(up) + 0.55 * relief_noise(up * radius_m * 0.001 / 380.0).x) * (1.0 - pow(abs(2.0 * sea_ice - 1.0), 4.0)));
		}
		ice = mix(sea_ice, ice, land);
	}
	// Detailed alpine peaks hold snow where the coarser cell mean would not (6.5 K/km lapse rate).
	float peak_t = v_annual_t - 6.5e-3 * max(v_elev - v_smooth, 0.0);
	// (land that reaches out over a sea cell has that cell's snow, which is none: there the cold decides)
	float snow_lies = max(ice, land * smoothstep(60.0, -40.0, v_smooth - ocean_level) * smoothstep(1.0, -3.0, v_annual_t));
	ice = max(ice, land * smoothstep(0.0, -6.0, peak_t));

	vec3 macro_nw = normalize(mix(up, normalize(v_normal.xyz), land));
	// Higher up the ground is drawn from the planet's chart, pixel by pixel, as the globe is.
	float eye_km = length(VERTEX) * radius_m * 0.001;
	float chart_w = relief_chart_on * smoothstep(PAINT_FROM_KM, PAINT_FULL_KM, eye_km);   // its colours
	float shape_w = relief_chart_on * smoothstep(CHART_FROM_KM, CHART_FULL_KM, eye_km);   // and its shapes
	// A mountain's spurs and crags that the triangles here are too wide to carry, until the chart's own shapes take over.
	float lean = 1000.0 * length(cross(macro_nw, up)) / max(dot(macro_nw, up), 0.2) / max(exaggeration, 1.0);   // m per km
	vec3 up_x = dFdx(up), up_y = dFdy(up);
	float grained = land * smoothstep(0.1, 0.6, eye_km) * (1.0 - shape_w) * step(0.5, relief_chart_on);
	float gully = 0.0;
	if (grained > 0.0 && lean > 25.0) {
		vec4 grain = grained * mountain_grain(up, up_x, up_y, above, lean, 0.016 * eye_km);
		macro_nw = normalize(macro_nw - exaggeration * 1e-3 * grain.xyz);
		gully = grain.w;
	}
	Relief relief;
	float drawn = 0.0;   // land painted from the chart
	if (chart_w > 0.0) {
		relief = terrain_relief(up, 0.016 * eye_km, land);
		float there = relief_land(relief);
		if (shape_w < 1.0) {   // the streamed ground's own height, where the two are near enough the same
			relief.height_m = mix(above, relief.height_m, shape_w);
			// The chart knows only the broad country. High up, a mountain's side is painted by how steep it really stands,
			// counted as the chart counts: a face of 30% is as much bare rock here as 43 m in a km there.
			relief.steep = max(relief.steep, lean / 7.0 * smoothstep(40.0, 130.0, lean) * smoothstep(600.0, 1500.0, above) * (1.0 - shape_w));
			relief.lake_km = mix(v_lake_edge < -14.0 ? -14.0 : v_lake_edge, relief.lake_km, shape_w);
		}
		vec3 near_nw = normalize(macro_nw - relief.fine * land * exaggeration * 1e-3);
		above = mix(above, relief_above(relief, there), shape_w);
		land = mix(land, there, shape_w);
		macro_nw = normalize(mix(mix(macro_nw, near_nw, chart_w), relief_normal(up, relief, exaggeration), shape_w));
		ice = mix(ice, land > 0.5 ? snow_lies : ice, chart_w);
		drawn = chart_w * land;
	}
	float own = land * (1.0 - chart_w);
	vec3 view_ws = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
#ifdef TRUE_COLOUR_ONLY
	float pbr_mode = day_night;
#else
	float pbr_mode = day_night * float(overlay == 0);
#endif
	pbr_mode *= 1.0 - forecast_on;

	vec3 col;
	vec3 final_nw = macro_nw;
	float rough = 0.85;
	float spec = 0.20;
	float natural_haze = 0.0;
	float ao = 1.0;
	vec3 emit = vec3(0.0);

#ifndef TRUE_COLOUR_ONLY
	if (overlay == 0) {
#else
	{
#endif
		// What the people made (fields, farmland) shows with what they know; the land itself shows everywhere.
		float known_detail = known_on > 0.0 ? smoothstep(0.05, 0.72, v_known) : 1.0;
		RiverSurface river = dry_ground();
		float view_dist = length(VERTEX);
		float cam_d_km = view_dist * radius_m * 0.001;
		float valley = aerial_detail ? 1.0 - smoothstep(38.0, 105.0, cam_d_km) : 0.0;
		float river_aa = clamp(sqrt(length(dFdx(up)) * length(dFdy(up))) * (radius_m * 0.001) * 0.60, 0.0002, 1.0);   // half a pixel, km
		if (rivers_on && above > -50.0 && cam_d_km < 980.0) {
			river = river_surface(v_river_km, river_aa, above, land, v_misc.z, valley);
		}
		natural_haze = valley;
		aerial_blend = smoothstep(0.18, 0.94, cam_d_km) * valley;
		// The terrain's own forest and stones take over past the instanced
		// trees' and boulders' far edge (scenery_view sets the handoffs).
		float parcels = 0.0;
		if (society_on > 0.0 && (v_society.g > 0.004 || v_pop_density > 0.62)) parcels = working_land(up);
		vec4 worked = v_society;
		float grade = length(cross(macro_nw, up));
		float grow = 1.0 - smoothstep(0.24, 0.40, grade);
		grow *= 1.0 - smoothstep(0.34, 0.83, v_society.a) * 0.6;
		grow *= 1.0 - smoothstep(0.20, 0.77, river.bank);
		worked.g *= parcels * known_detail * grow;
		float canopy_left = 1.0 - woodland_clearance(v_society.g, v_pop_density, parcels);
		// Between a wooded cell and an open one the forest's edge wanders.
		float wooded = v_tree_density;
		if (wooded > 0.02 && wooded < 0.98) wooded += 5.5 * wooded * (1.0 - wooded) * front_noise(up);
		vec2 forest = (1.0 - barren(life_here.x)) * vec2(smoothstep(0.06, 0.88, wooded) * canopy_left * stand_grown(life_here.x, up, 0.22, 0.45),
			smoothstep(forest_handoff_km.x * 0.72, forest_handoff_km.y, cam_d_km) * max(society_on, step(0.001, life_grow)));
		float boulder_gate = smoothstep(boulder_handoff_km.x * 0.75, boulder_handoff_km.y, cam_d_km);
#ifdef PLAIN_GROUND
		// The Low preset: no kinds and, as on the globe, no fine detail (the
		// literals let the compiler drop those paths).
		GroundMix gm = ground_mix(vec4(0.0), vec4(0.0), vec4(0.0));
		const float detail = 0.0;
#else
		GroundMix gm = ground_mix(v_ground0, v_ground1, v_ground2);
		float detail = 1.0;
#endif
		// Close in the land is painted (land_paint.gdshaderinc); the planet's own surface takes over with
		// distance. Where the painter covers the whole pixel the planet's surface is never worked out.
#ifdef CLOSE_PAINTED_ONLY
		float painted = 1.0 - chart_w;
#else
		float painted = 1.0 - max(smoothstep(860.0, 1080.0, cam_d_km), chart_w);
#endif
		vec2 ground_m = vec2(v_misc.w, v_normal.w);
		vec2 gm_dx = dFdx(ground_m);
		vec2 gm_dy = dFdy(ground_m);
		vec3 pos_dx = dFdx(VERTEX);
		vec3 pos_dy = dFdy(VERTEX);
		LandPaint paint;
		paint.rock = 0.0;
		paint.snow = 0.0;
		paint.bump = vec2(0.0);
		PlanetSurface surf;
		surf.albedo = vec3(0.0);
		surf.cover = vec4(0.0);
		surf.normal_ws = macro_nw;
		surf.roughness = 0.9;
		surf.specular = 0.2;
		surf.ao = 1.0;
		surf.emission = vec3(0.0);
		// Wide tiles adjust the height beside the shore to place the waterline.
		// For distant water colour use the cell bathymetry instead. Keep the
		// local bed for surf, and the original land mask at every distance.
		float water_elev = shape_w > 0.0 ? ocean_level + above : mix(v_elev, min(v_smooth, ocean_level),
			(1.0 - land) * smoothstep(120.0, 700.0, cam_d_km));
#ifdef CLOSE_PAINTED_ONLY
		if (land < 1.0) surf = evaluate_close_ocean(
			up, view_ws, land, water_elev, ice, v_current, vec2(v_wind_u, v_wind_v),
			v_air, life_here, river.wet * river.coverage
		);
#else
		float whole = relief_chart_on > 0.0 ? 0.0 : land;   // (land is painted further down, close in and from the chart)
		if (painted < 1.0 && whole > 0.0 || land < 1.0) surf = evaluate_true_colour_surface(
			up, macro_nw, view_ws, whole, water_elev, v_smooth, v_annual_t, v_rain, ice,
			v_current, vec2(v_wind_u, v_wind_v), v_air, life_here, worked,
			forest, river.wet * river.coverage, boulder_gate,
			gm, (painted < 1.0 && cam_d_km > 600.0) ? 0.0 : detail, tile_face
		);
#endif
		col = surf.albedo;
		final_nw = surf.normal_ws;
		rough = surf.roughness;
		spec = surf.specular;
		ao = surf.ao;
		vec2 cube_lp = vec2(0.0);
		vec3 cube_e = vec3(0.0);
		vec3 cube_n = vec3(0.0);
		bool cube_ready = false;
		// The painted sea ends where the tiles do, in deep water, and the globe's own goes on from there:
		// far off, the one passes into the other over the shelf's edge, not along the tiles' straight sides.
		float sea_close = (1.0 - smoothstep(120.0, 700.0, cam_d_km))
			* (1.0 - smoothstep(25.0, 220.0, ocean_level - water_elev) * smoothstep(45.0, 170.0, cam_d_km));
		// Over a shallow sea it ends well off the shore, before the tiles do.
		if (chart_w > 0.0) sea_close *= 1.0 - chart_w * smoothstep(26.0, 52.0, relief.shore_km);
		if (land < 1.0) {
			cube_local_km(up, tile_face, cube_lp, cube_e, cube_n);
			cube_ready = true;
			// (in the sea the lake's number is a river's silt: DrawnLand)
			float from_river = river.to_lake ? 0.0 : river.open * river.meet;
			paint_sea(up, view_ws, ground_m, gm_dx, gm_dy, cube_e, cube_n, max(-above, river.depth_m * from_river),
				max(clamp((-v_lake_edge / 14.0 - 1.0) / 0.3, 0.0, 1.0), river.silt * from_river),
				ice, v_annual_t, clamp(gm.k2.z + gm.k2.x, 0.0, 1.0), clamp(gm.volcanic + gm.k1.w, 0.0, 1.0),
				vec2(v_wind_u, v_wind_v), v_air, sea_close, col, final_nw, rough, spec);
		}
		float paint_on = painted * land;
		vec2 pending_bump = vec2(0.0);
		if (paint_on > 0.0) {
			// What grows: what the simulation counts, and once life has come, the turf the climate feeds.
			float turf = smoothstep(180.0, 620.0, v_rain) * smoothstep(-9.0, 1.0, v_annual_t);
			if (open_world > 0.0 && life_grow <= 0.0) turf = 0.0;   // (before the age of peoples only what the simulation has growing)
			float growth = life_here.x < 1e6 ? max(smoothstep(0.02, 0.55, life_here.y) * 0.8, turf) * life_shown(life_here.x, 30.0) : 0.0;
			if (!cube_ready) {
				cube_local_km(up, tile_face, cube_lp, cube_e, cube_n);
				cube_ready = true;
			}
			paint = land_paint(up, macro_nw, cube_lp, ground_m, gm_dx, gm_dy, (v_elev - ocean_level) * exaggeration, above, v_elev - v_smooth, cam_d_km,
				v_rain, v_annual_t, growth, forest.x, forest.y, clamp(worked.g * 1.6, 0.0, 1.0), ice, river.bank, gully, gm);
			col = mix(col, paint.colour, paint_on);
			final_nw = normalize(mix(final_nw, paint.normal_ws, paint_on));
			pending_bump = paint.bump * paint_on;
			rough = mix(rough, paint.rough, paint_on);
			spec = mix(spec, 0.14, paint_on);
			surf.cover = mix(surf.cover, vec4(paint.grass, paint.snow, paint.rock, 0.0), paint_on);
		}
		if (drawn > 0.0) {
			float turf = smoothstep(180.0, 620.0, v_rain) * smoothstep(-9.0, 1.0, v_annual_t);
			if (open_world > 0.0 && life_grow <= 0.0) turf = 0.0;
			float growth = life_here.x < 1e6 ? max(smoothstep(0.02, 0.55, life_here.y), 0.8 * turf) * life_shown(life_here.x, 30.0) : 0.0;
			vec3 ground, lie;
			float snow, ground_rough;
			float kinds = clamp(dot(gm.k0 + gm.k1 + gm.k2, vec4(1.0)), 0.0, 1.0);
			paint_far_land(up, relief, v_annual_t, v_rain, snow_lies, growth, forest.x,
				vec4(ground_colour(gm, v_annual_t, v_rain, smoothstep(120.0, 2200.0, v_rain), vec3(0.5)), kinds), ground, snow, ground_rough, lie);
			ground = far_rivers(ground, up, relief, snow, cam_d_km, 900.0);
			drawn = mix(drawn, chart_w, smoothstep(0.5, 0.9, min(ice, snow)));   // (snow runs on from the shore over the ice: no line between them)
			col = mix(col, ground, drawn);
			final_nw = normalize(mix(final_nw, normalize(macro_nw - 0.012 * lie), drawn));
			pending_bump *= 1.0 - drawn;
			float px_m = max(length(gm_dx), length(gm_dy));
			float grain = drawn * smoothstep(110.0, 30.0, px_m) * (1.0 - 0.6 * snow);
			if (grain > 0.0) {   // broken rock on the slopes, finer than any valley
				float lod = log2(max(px_m, 1e-4) * 256.0);
				float broken = mix(0.34, 0.95, smoothstep(8.0, 44.0, relief.steep));
				pending_bump += grain * broken * (paint_slope_lod(ground_m, 2048.0, lod - 11.0) + 0.8 * paint_slope_lod(ground_m + 91.0, 512.0, lod - 9.0));
				ground *= 1.0 + grain * broken * 0.9 * (paint_noise_lod(ground_m, 2048.0, lod - 11.0).g - 0.5);
			}
			rough = mix(rough, ground_rough, drawn);
			spec = mix(spec, mix(0.08, 0.22, snow), drawn);
			ao = mix(ao, 1.0, drawn);
			surf.cover = mix(surf.cover, vec4(growth * (1.0 - snow), snow, 0.0, 0.0), drawn);
		}

		// From the height of the clouds a river lies in the damp green or grey of its valley floor, which fades out into the land.
		if (river.margin_m.y > 0.0 && drawn > 0.0) {
			float beside = max(river.margin_m.x * 0.001, 0.0) / max(river_aa, 1e-5);
			float damp = drawn * smoothstep(6.0, 26.0, cam_d_km) * exp(-beside * beside / mix(5.0, 1.6, smoothstep(0.15, 0.5, river_aa))) * (1.0 - smoothstep(0.35, 0.75, river_aa)) * (1.0 - smoothstep(0.2, 0.6, ice))
				* smoothstep(0.1, 0.9, river.margin_m.y * 0.001 / max(river_aa, 1e-5)) * river_seen(river.margin_m.y * 0.001, max(river_aa, 1e-5));
			vec3 floor_col = mix(col * vec3(0.66, 0.72, 0.62), vec3(dot(col, vec3(0.33))) * vec3(0.62, 0.78, 0.44), 0.45);
			// in green country woods line the water, with open meadow and sand between them
			floor_col = mix(floor_col, mix(vec3(0.026, 0.044, 0.018), col * vec3(1.28, 1.16, 0.92), smoothstep(0.02, 0.34, soft_value(up * radius_m * 0.001 / 7.0 + 12.0) + 0.6 * soft_value(up * radius_m * 0.001 / 2.4 + 32.0))), smoothstep(450.0, 1000.0, v_rain));
			float greens = life_here.x < 1e6 ? smoothstep(0.02, 0.35, life_here.y) * life_shown(life_here.x, 30.0) : 0.0;   // before life the floor is only wet earth
			col = mix(col, mix(col * vec3(0.62, 0.60, 0.60), floor_col, greens), 0.75 * damp);
			// Nearer, the plain it floods: meadow and silt with trees along the water, as wide as the river is great.
			vec3 here = up * radius_m * 0.001;
			float plain_km = (0.7 + 7.0 * river.margin_m.y * 0.001) * clamp(1.0 + 1.3 * soft_noise(here / 5.3 + 6.0).x, 0.3, 2.2);
			float off_km = max(river.margin_m.x * 0.001, 0.0) / plain_km;
			float flooded = drawn * smoothstep(6.0, 26.0, cam_d_km) * smoothstep(0.45, 0.14, river_aa) * exp(-off_km * off_km) * (1.0 - smoothstep(0.2, 0.6, ice)) * (1.0 - smoothstep(16.0, 50.0, relief.steep));
			if (flooded > 0.01) {
				float trees = greens * smoothstep(-0.05, 0.25, soft_noise(here / 1.5 + 2.0).x + 0.6 * soft_noise(here / 0.5).x) * smoothstep(250.0, 700.0, v_rain);
				vec3 meadow = mix(col * vec3(1.18, 1.10, 0.92), vec3(0.120, 0.128, 0.052), 0.45 * greens * smoothstep(250.0, 700.0, v_rain));
				col = mix(col, mix(meadow, vec3(0.036, 0.056, 0.024), 0.75 * trees), 0.70 * flooded);
			}
			river.bank *= 1.0 - smoothstep(6.0, 26.0, cam_d_km);
		}

		// The banks: a band of wet, darker ground strewn with rounded cobbles,
		// each lit on its sunward side.
#ifndef PLAIN_GROUND
		if (river.bank > 0.001) {
			if (!cube_ready) {
				cube_local_km(up, tile_face, cube_lp, cube_e, cube_n);
				cube_ready = true;
			}
			// Moist alluvium on the floodplain. Gravel resolves at the water's
			// edge in metres, so it cannot turn into house-sized white slabs.
			vec3 grit = ground_noise(cube_lp, 0.036);
			float cobble = smoothstep(0.53, 0.73, grit.b) * pattern_shown(cube_lp, 0.003);
			vec3 stones = vec3(0.31, 0.26, 0.18) * mix(0.68, 1.12, grit.g);
			vec3 wet = col * vec3(0.65, 0.71, 0.62);
			vec3 bank_col = mix(wet * (0.90 + 0.2 * grit.r), stones, cobble * 0.72);
			float b = river.bank * (1.0 - smoothstep(0.35, 0.8, ice));
			col = mix(col, bank_col, b * 0.9);
			rough = mix(rough, 0.50, b * 0.6);
		}
#endif

		// Broken bands follow the height contours. Close up, grain separates
		// from broad washes and the thin outcropping seams resolve.
		if (v_stain.a > 0.18 && land > 0.0) {
			if (!cube_ready) {
				cube_local_km(up, tile_face, cube_lp, cube_e, cube_n);
				cube_ready = true;
			}
			vec3 pigment = v_stain.rgb / v_stain.a;
			vec3 grain = ground_noise_open(cube_lp, 6.0);
			float bed = abs(fract(v_elev / 135.0 + grain.r * 0.42) - 0.5);
			float seam = 1.0 - smoothstep(0.055, 0.16, bed);
			float wash = smoothstep(0.48, 0.69, grain.r + grain.b * 0.16);
			float patch = mix(seam, wash, smoothstep(0.22, 0.8, pigment.g));
			float show = smoothstep(0.18, 0.76, v_stain.a) * land * (1.0 - ice);
			float laid = patch * 0.82;
			if (paint_on > 0.0) {
				// Close in the mineral shows where it would: through the bare rock, and as small
				// weathered outcrops in the turf.
				vec3 speck = ground_noise_open(cube_lp, 0.31);
				float outcrop = 0.16 * smoothstep(0.655, 0.73, 0.62 * speck.r + 0.38 * speck.b) * (0.55 + 0.45 * smoothstep(0.35, 0.6, grain.r));
				laid = mix(laid, max(paint.rock * (0.22 + 0.40 * seam), outcrop * 0.62), paint_on);
				laid *= mix(1.0, 0.22, smoothstep(2.0, 14.0, cam_d_km));   // a tint on the far hills: chalk laid on whole would burn white there
			}
			laid *= mix(1.0, 0.22, drawn);   // (so too on land drawn from the chart)
			col = mix(col, pigment * (0.7 + 0.5 * grain.b), show * laid);
		}
		float pixel_km = max(0.0001, length(fwidth(up)) * radius_m * 0.0005);
		if (society_on > 0.0 && known_detail > 0.001 && land > 0.0 && (v_society.g > 0.0 || v_herds > 0.0)) {
			float show = land * known_detail * (1.0 - smoothstep(0.02, 0.4, ice)) * (1.0 - river.bank);
			vec3 fields = farmland(col, up, pixel_km, v_elev, v_annual_t, v_rain, v_misc.z, aerial_blend,
				view_ws, final_nw, valley * show * grow);
			col = mix(col, fields, show * grow);
		}
		float track_wear = 0.0;
#ifndef NO_ULTRA_CLOSE
		if (approach_count > 1 && cam_d_km < 10.0 && known_detail > 0.0) {
			float d = distance_to_track(up);
			float aa = max(0.5, pixel_km * 1000.0);
			float brush = texture(terrain_noise_tex, v_river_km * 24.0).g;
			float wear = 1.0 - smoothstep(1.7 - aa, 2.5 + aa + brush, d);
			vec3 earth = mix(vec3(0.135, 0.090, 0.055), vec3(0.285, 0.200, 0.120) * (0.84 + 0.31 * brush), wear);
			float edge = 1.0 - smoothstep(3.0 - aa, 5.3 + aa, d);
			col = mix(col, earth, edge * land * known_detail * (1.0 - smoothstep(2.5, 10.0, cam_d_km)));
			track_wear = edge * known_detail;
		}
#endif
		// Wrapped at 4096 m by the terrain builder. Derive the footprint
		// before branching so both banks and water have valid mip levels.
		if (river.coverage > 0.0) {
			float chart = smoothstep(860.0, 980.0, cam_d_km);
			vec3 water = river.colour;
			vec3 water_n = up;
			float exposed = 0.0;
			float facets = 0.0;
			{
				// Cooler reflected sky and a quieter band of shallow water.
				float shallows = smoothstep(0.18, 0.38, water.g);
				water = mix(water, vec3(0.023, 0.117, 0.132), 0.26 + 0.35 * shallows);
				water = mix(water, vec3(0.016, 0.058, 0.082), u_air_on * smoothstep(20.0, 60.0, cam_d_km));
				if (valley > 0.0 && river.wet > 0.0) {
					// Use the same sky at the bridge and in the distance. The
					// mipmapped ripples disappear as their footprint shrinks.
#ifndef NO_ULTRA_CLOSE
					if (cam_d_km < 2.0) {
						vec2 drift = vec2(0.008, 0.017) * river_flow_time;
						// Crossing wave trains break up the reflected silhouettes.
						mat2 waves = mat2(vec2(2.0, 3.0), vec2(-1.0, 5.0)) / 128.0;
						vec2 river_ripple = textureGrad(water_normal_tex, waves * ground_m + drift,
							waves * gm_dx, waves * gm_dy).rg - 0.5;
						river_ripple += textureGrad(water_normal_tex, ground_m / 16.0 - drift.yx,
							gm_dx / 16.0, gm_dy / 16.0).rg - 0.5;
						facets = clamp(dot(river_ripple, vec2(1.15, 0.8)), -0.23, 0.31);
						water_n = normalize(up + (river_east * river_ripple.x + river_north * river_ripple.y)
							* 0.35 * (1.0 - smoothstep(0.7, 2.0, cam_d_km)));
					}
#endif
					vec3 sky = sample_ocean_sky(reflect(-view_ws, water_n), up, sun_dir, v_air.x, v_air.y) * mix(vec3(1.0), vec3(0.90, 1.0, 1.04), u_air_on);
					sky /= 1.0 + 1.3 * u_air_on * dot(sky, vec3(0.3, 0.59, 0.11));   // a low sun's path glows, it does not burn out
					float grazing = pow(1.0 - clamp(dot(view_ws, water_n), 0.0, 1.0), mix(4.0, 2.6, u_air_on));
					vec3 channel = mix(water * vec3(0.20, 0.30, 0.48), vec3(0.012, 0.040, 0.062), 0.60);
					channel = mix(channel, vec3(0.009, 0.026, 0.031), 0.85 * u_air_on);
					float glint = smoothstep(0.24, 0.72, texture(terrain_noise_tex, v_river_km * 1.7).r);
					vec3 reflected = mix(channel, sky, 0.10 + (0.34 + 0.42 * glint) * grazing);
					// Only cast the canopy's shade while its crowns are visible.
					reflected *= 1.35;
					water = mix(water, reflected * (1.0 - 0.58 * river.fringe * aerial_blend), valley);
					// Cold reaches reflect the shaded banks and broken shelves of snow.
					float frost = valley * smoothstep(0.32, 0.91, ice);
					float trees = forest.x * canopy_left * (1.0 - frost);
					vec3 edge_reflection = vec3(0.023, 0.052, 0.031) * (0.54 + glint);
					water = mix(water, edge_reflection, trees * valley * river.reflection);
					if (frost > 0.0) {
						vec3 deep = vec3(0.017, 0.050, 0.088) * (0.64 + 0.73 * glint);
						water = mix(water, deep, frost);
					}
#ifndef NO_ULTRA_CLOSE
					water *= 1.0 + facets * (1.0 - smoothstep(0.7, 2.0, cam_d_km));
					// Bars sit inside the true channel. Keep their outline fixed
					// to the planet as the river grid recentres or the water moves.
					float reach = min(9.0, 0.24 * river.margin_m.y);
					float aa_m = river_aa * 1000.0;
					if (reach > aa_m && -river.margin_m.x < reach + 3.0 && cam_d_km < 4.0) {
						vec3 site = up * radius_m;
						float bend = value_noise(site / 27.0);
						float tongue = value_noise(site / 6.0);
						vec3 grit = textureGrad(terrain_noise_tex, ground_m / 16.0, gm_dx / 16.0, gm_dy / 16.0).rgb;
						float gravel = smoothstep(0.16, 0.79, grit.g);
						float deposit = smoothstep(0.28, 0.78, 0.48 * bend + 0.39 * tongue + 0.13 * gravel);
						float edge_m = river.margin_m.x + reach * deposit;
						float fade = (1.0 - smoothstep(1.0, 4.0, cam_d_km)) * smoothstep(aa_m, 3.0 * aa_m, reach);
						fade *= smoothstep(-3.0, 0.0, river.margin_m.x + reach);
						exposed = fade * smoothstep(-aa_m, aa_m, edge_m);
						vec3 stone = mix(vec3(0.048, 0.037, 0.025), vec3(0.15, 0.11, 0.082), gravel);
						stone = mix(stone, vec3(0.48, 0.57, 0.64), frost * smoothstep(0.21, 0.54, gravel));
						SurfaceDetail pebbles = sd_fetch(ground_m / 4.0, gm_dx / 4.0, gm_dy / 4.0, SD_GRAVEL);
						stone *= pebbles.tint * pebbles.ao * (0.74 + 0.54 * grit.b);
						float bed = smoothstep(-2.8, 0.3, edge_m) * fade;
						water = mix(water, stone * vec3(0.38, 0.54, 0.62), 0.64 * bed);
						water = mix(water, stone * (0.58 + 0.54 * tongue), exposed);
					}
#endif
				} else if (!aerial_detail && river.wet > 0.0) {
					// Low and Medium: the same dark channel with the sky in it, without the ripples, trees and bars.
					vec3 sky = sample_ocean_sky(reflect(-view_ws, up), up, sun_dir, v_air.x, v_air.y);
					sky /= 1.0 + 1.3 * dot(sky, vec3(0.3, 0.59, 0.11));
					float grazing = pow(1.0 - clamp(dot(view_ws, up), 0.0, 1.0), 2.6);
					vec3 still = mix(mix(water, vec3(0.012, 0.040, 0.050), 0.80), sky, 0.10 + 0.52 * grazing) * 1.35;
					water = mix(water, still, u_air_on * (1.0 - smoothstep(38.0, 105.0, cam_d_km)));
				}
			}
#ifndef NO_ULTRA_CLOSE
			// At metre scale the sun cascades can lose the narrow deck.
			// Project its actual span onto the channel under the current sun.
			if (bridge_deck.w > 0.0 && cam_d_km < 3.0) {
				vec3 sun = sun_dir - up * dot(up, sun_dir);
				vec3 v = (up - bridge_start) * radius_m + sun * bridge_deck.w / max(dot(up, sun_dir), 0.17);
				vec3 ab = bridge_deck.xyz * radius_m;
				ab -= up * dot(up, ab);
				float d = length(v - ab * clamp(dot(v, ab) / max(dot(ab, ab), 0.001), 0.0, 1.0));
				float penumbra = smoothstep(1.1, 3.4 + pixel_km * 1000.0, d);
				water *= mix(1.0, 0.43 + 0.57 * penumbra, smoothstep(0.07, 0.25, dot(up, sun_dir)));
			}
#endif
			if (river.churn > 0.0) {
				// Water full of air goes milky before it goes white.
				water = mix(water, mix(vec3(0.045, 0.105, 0.115), vec3(0.340, 0.395, 0.430), smoothstep(0.15, 0.85, river.churn)), smoothstep(0.0, 0.45, river.churn));
				exposed = max(exposed, 0.9 * river.churn);
			}
			// In the cold it freezes over: snow on grey ice, swept bare in places.
			float frozen = smoothstep(0.35, 0.80, ice);
			if (frozen > 0.0) {
				float swept = texture(terrain_noise_tex, ground_m / 310.0).g * 0.6 + texture(terrain_noise_tex, ground_m / 43.0).r * 0.4;
				vec3 sheet = mix(vec3(0.120, 0.190, 0.240), vec3(0.330, 0.400, 0.460), smoothstep(0.30, 0.62, swept));
				water = mix(water, sheet, 0.92 * frozen);
				exposed = max(exposed, frozen);
			}
			// Where the bed drops away the river falls: white ropes of water, drawn long by their speed, that
			// break into spray below. Frozen, they hang still.
			float falling = smoothstep(0.40, 0.68, grade) * (1.0 - smoothstep(9.0, 26.0, cam_d_km));
			if (falling > 0.002) {
				float down_m = v_elev * mesh_exaggeration + (frozen > 0.5 ? 0.0 : 34.0 * river_flow_time);
				// (the ground axis that runs most nearly along the lip)
				vec3 step_x = dFdx(up) * dFdy(ground_m.y) - dFdy(up) * dFdx(ground_m.y);
				vec3 step_y = dFdy(up) * dFdx(ground_m.x) - dFdx(up) * dFdy(ground_m.x);
				float across_m = abs(dot(normalize(step_x + 1e-12), macro_nw)) < abs(dot(normalize(step_y + 1e-12), macro_nw)) ? ground_m.x : ground_m.y;
				float ropes = texture(terrain_noise_tex, vec2(across_m / 61.0, down_m / 760.0)).r * 0.45
					+ texture(terrain_noise_tex, vec2(across_m / 23.0 + 0.3, down_m / 330.0)).b * 0.35
					+ texture(terrain_noise_tex, vec2(across_m / 8.0 + 0.7, down_m / 140.0)).g * 0.20;
				vec3 veil = mix(vec3(0.130, 0.205, 0.220), vec3(0.690, 0.735, 0.735), smoothstep(0.36, 0.58, ropes));
				veil = mix(veil, vec3(0.330, 0.480, 0.560) + 0.35 * vec3(ropes), 0.7 * frozen);
				water = mix(water, veil, 0.95 * falling);
				exposed = max(exposed, falling);   // foam, not a mirror
			}
			// From high up a thread of dark water in the colours of its valley, not a line drawn over them.
			float thread = smoothstep(12.0, 42.0, cam_d_km);
			vec3 run = mix(vec3(0.022, 0.094, 0.132), vec3(0.092, 0.108, 0.084), 0.55 * smoothstep(0.0, 0.40, soft_value(up * radius_m * 0.001 / 160.0 + 5.0)));   // clear here, brown with silt there
			water = mix(water, mix(mix(run, col * vec3(0.55, 0.68, 0.70), 0.24), col * vec3(0.74, 0.82, 0.90), frozen), thread);
			// (on the sea's side of the shore the sea's own painter has drawn it)
			float over = river.coverage * (1.0 - (1.0 - land) * (river.to_lake ? 0.0 : river.meet));
			if (drawn > 0.0) over *= 1.0 - drawn * thread * max(1.0 - land, smoothstep(-0.6, 0.6, relief.lake_km));   // (a lake or a bay it runs through hides it)
			col = mix(col, water, over * (1.0 - chart));
			float wet = over * river.wet * (1.0 - exposed) * (1.0 - 0.8 * thread);
			pending_bump *= (1.0 - wet);
			final_nw = normalize(mix(final_nw, water_n, wet * (0.9 + 0.1 * valley)));
			float mirror = valley * (1.0 - smoothstep(0.65, 1.25, cam_d_km));
			rough = mix(rough, mix(0.42, 0.11, mirror), wet);
			spec = mix(spec, 0.082, wet);
			if (river.meet > 0.0 && !river.to_lake && land > 0.0) {
				// The sea reaches up into the river's mouth.
				if (!cube_ready) {
					cube_local_km(up, tile_face, cube_lp, cube_e, cube_n);
					cube_ready = true;
				}
				vec3 sea = col;
				vec3 sea_nw = final_nw;
				float sea_rough = rough;
				float sea_spec = spec;
				paint_sea(up, view_ws, ground_m, gm_dx, gm_dy, cube_e, cube_n, river.depth_m, river.silt, ice, v_annual_t,
					clamp(gm.k2.z + gm.k2.x, 0.0, 1.0), clamp(gm.volcanic + gm.k1.w, 0.0, 1.0), vec2(v_wind_u, v_wind_v), v_air,
					1.0 - smoothstep(120.0, 700.0, cam_d_km), sea, sea_nw, sea_rough, sea_spec);
				float into = river.meet * river.channel * land * (1.0 - chart);
				col = mix(col, sea, into);
				final_nw = normalize(mix(final_nw, sea_nw, into));
				rough = mix(rough, sea_rough, into);
				spec = mix(spec, sea_spec, into);
			}
		}

		// Close-range surface detail (surface_detail.gdshaderinc): grass blades, clods, pebbles, cracked
		// mud, leaf litter and rock, modelled in Blender, chosen from what the ground already shows
		// here. It only modulates that colour, so the biome, season and fields still decide it.
#if !defined(PLAIN_GROUND) && !defined(NO_ULTRA_CLOSE)
		float sd_on = sd_fade(max(length(gm_dx), length(gm_dy))) * land * (1.0 - river.coverage);
		if (sd_on > 0.001) {
			vec4 cover = surf.cover;
			float open_ground = 1.0 - cover.x;
			float lush = smoothstep(300.0, 900.0, v_rain) * smoothstep(-2.0, 8.0, v_annual_t);
			float under_trees = clamp(forest.x * 1.3, 0.0, 1.0);
			float kinds = dot(gm.k0 + gm.k1 + gm.k2, vec4(1.0));
			float rock_kind = gm.k1.x + gm.k1.y + gm.k1.z + gm.k1.w;
			float steep = max(cover.z, smoothstep(0.14, 0.48, grade));
			float tilled = clamp(worked.g * 1.5, 0.0, 1.0);
			float bare_bank = river.bank * open_ground;  // grass on a bank keeps its own texture
			vec4 w0 = vec4(
				cover.x * lush * (1.0 - under_trees),                                   // grass
				cover.x * (1.0 - lush) * (1.0 - under_trees) + 0.4 * tilled,             // dry grass, stubble
				open_ground * (gm.k0.x + max(1.0 - kinds, 0.0)) + 0.6 * tilled + 1.5 * track_wear,  // soil
				open_ground * (gm.k0.z + gm.k0.w) + cover.w * (1.0 - gm.k2.z));          // sand
			vec4 w1 = vec4(
				max(steep, open_ground * rock_kind),                                      // rock
				open_ground * (gm.k2.z + 0.7 * gm.k2.x) + cover.w * gm.k2.z + 0.45 * bare_bank,  // gravel
				open_ground * (0.8 * gm.k2.y + 0.5 * gm.k0.y) + 0.7 * bare_bank,           // mud
				0.0);
			vec2 w2 = vec2(cover.x * under_trees, cover.x * gm.k0.y * 0.8);              // litter, moss
			float bare_snow = 1.0 - cover.y;
			w0 *= bare_snow;
			w1 *= bare_snow;
			w2 *= bare_snow;
			w1.w = cover.y;
			SurfaceDetail sd = ground_detail(ground_m, gm_dx, gm_dy, w0, w1, w2);
			col *= mix(vec3(1.0), sd.tint * mix(1.0, sd.ao, 0.5), sd_on);
			rough = mix(rough, sd.rough, 0.5 * sd_on);
			pending_bump += sd.slope * sd_on;
		}
#endif
		if (dot(pending_bump, pending_bump) > 1e-6) {
			vec3 n_view = normalize((VIEW_MATRIX * vec4(final_nw, 0.0)).xyz);
			vec3 bent = sd_perturb_view(n_view, pos_dx, pos_dy, gm_dx, gm_dy, pending_bump);
			final_nw = normalize((INV_VIEW_MATRIX * vec4(bent, 0.0)).xyz);
		}

		if (drawn < 0.999) {
			vec3 was_col = col, was_nw = final_nw;
			vec2 was = vec2(rough, spec);
			col = regional_colour(col, up, macro_nw, own, water_elev - ocean_level, ice, cam_d_km);
			orbit_look(up, macro_nw, own, water_elev - ocean_level, ice, season_pack, v_annual_t, barren(life_here.x), cam_d_km, col, final_nw, rough, spec);
			col = mix(col, was_col, drawn);
			final_nw = normalize(mix(final_nw, was_nw, drawn));
			rough = mix(rough, was.x, drawn);
			spec = mix(spec, was.y, drawn);
		}
#if defined(TRUE_COLOUR_ONLY) || defined(PLAIN_GROUND)
		paint_marks(up, land * (1.0 - river.wet * river.coverage), v_marks,
			max(surf.cover.x, smoothstep(0.02, 0.55, life_here.y) * life_shown(life_here.x, 30.0)), ice, cam_d_km, col, rough, spec, emit);
		if (lava_count > 0) {
			vec4 lava = lava_at(up);
			col = mix(col, vec3(0.05, 0.046, 0.044), lava.w * land);
			emit += lava.rgb * land * mix(1.35, 0.65, smoothstep(-0.12, 0.12, dot(up, sun_dir)));
		}
#endif
		// Lakes, inland seas, and dry salt pans, where the terrain builder set their edges. Laid over
		// every ground layer above, so none of them shows through standing water; the veil and aerial
		// perspective below still apply.
		bool pan_near = shape_w > 0.5 ? relief.pan > 0.02 && relief.lake_km < 0.0 : v_lake_edge < -14.0;
		if (lake_on > 0.0 && land > 0.001 && (shape_w > 0.0 ? relief.lake_km > -13.0 || pan_near : v_lake_edge != -14.0)) {
			vec4 lk_best = vec4(0.0);
			for (int i = 0; i < 3; i++) {
				vec4 lki = fetch_lake(int(v_districts[i] + 0.5));
				if (lki.a > lk_best.a || (lki.a == lk_best.a && lki.b > lk_best.b)) lk_best = lki;
			}
			bool pan = pan_near;
			if (painted < 1.0) {
				if (lk_best.a <= 0.0) lk_best = vec4(v_elev + 30.0, 0.0, 4.0, 1.0);   // (its water has wandered out of the cells here)
				lk_best.a = pan ? 0.25 : 1.0;
				apply_lake_surface(up, view_ws, vec2(v_wind_u, v_wind_v), v_air, ice,
					shape_w > 0.0 ? (pan ? (relief.pan - 0.5) * 28.0 : relief.lake_km) : (pan ? (-v_lake_edge / 14.0 - 1.5) * 28.0 : v_lake_edge),
					mix(lk_best.r - v_elev, 34.0 * max(relief.lake_km, 0.0), shape_w), lk_best, chart_w > 0.0 ? drawn : land, col, final_nw, rough, spec);
			}
			if (painted > 0.0 && v_lake_edge != -14.0) {
				if (!cube_ready) {
					cube_local_km(up, tile_face, cube_lp, cube_e, cube_n);
					cube_ready = true;
				}
				LakeLook look;
				look.colour = col;
				look.normal_ws = final_nw;
				look.rough = rough;
				look.spec = spec;
				// A river's last stretch is the lake's water too, as deep in as its own bank is far.
				float channel = river.to_lake ? river.channel : 0.0;
				float edge = max(v_lake_edge, mix(v_lake_edge, max(0.05, -0.001 * river.margin_m.x), channel));
				paint_lake(up, view_ws, ground_m, gm_dx, gm_dy, cube_e, cube_n, edge, lk_best.r - v_elev, lk_best,
					cam_d_km, ice, v_rain, v_annual_t, vec2(v_wind_u, v_wind_v), v_air, river.to_lake ? river.silt * river.open * river.meet : 0.0,
					paint_on * mix(1.0, max(river.meet, smoothstep(-0.02, 0.0, v_lake_edge)), channel), look);
				col = look.colour;
				final_nw = look.normal_ws;
				rough = look.rough;
				spec = look.spec;
			}
		}
		if (wonder_count > 0) {      // (a river and a lake keep their own water)
			float open_land = land * (1.0 - river.coverage) * (lake_on > 0.0 ? 1.0 - smoothstep(-0.02, 0.02, v_lake_edge) : 1.0) * (1.0 - clamp(worked.g * 1.6, 0.0, 1.0));
			WonderLook look = WonderLook(col, final_nw, rough, spec, vec3(0.0));
			paint_wonder(up, view_ws, ground_m, max(length(gm_dx), length(gm_dy)), grade, forest.x, max(ice, snow_lies), v_air, open_land, look);
			col = look.colour;
			final_nw = look.normal_ws;
			rough = look.rough;
			spec = look.spec;
			emit += look.emit;
		}
		// Rained on: soil and leaves darken and shine, water gathers in the level places, and close by
		// each drop leaves a ring in it.
		float soaked = clamp(v_life.z * 1.5, 0.0, 1.0) * (1.0 - smoothstep(0.1, 0.6, ice)) * day_night;
		if (soaked > 0.01) {
			float water_here = max(river.wet * river.coverage, max(1.0 - land, lake_on > 0.0 ? smoothstep(-0.02, 0.02, v_lake_edge) : 0.0));
			float ground = land * (1.0 - water_here);
			float level = smoothstep(0.965, 0.998, dot(final_nw, up));
			float pools = 0.0;
			if (cam_d_km < 6.0) {
				vec3 dip = texture(terrain_noise_tex, ground_m / 128.0).rgb;
				pools = level * smoothstep(0.50, 0.60, dip.r * 0.6 + texture(terrain_noise_tex, ground_m / 16.0).g * 0.4) * (1.0 - smoothstep(2.0, 6.0, cam_d_km));
			}
			float shine = soaked * ground;
			col *= mix(vec3(1.0), vec3(0.60, 0.63, 0.68), shine * mix(0.85, 1.0, pools));
			rough = mix(rough, mix(0.52, 0.10, pools), shine * 0.8);
			spec = mix(spec, mix(0.32, 0.60, pools), shine * 0.8);
			final_nw = normalize(mix(final_nw, up, shine * pools * 0.85));
			float falling = u_air_mood.y * u_air_on * (1.0 - smoothstep(0.18, 0.55, cam_d_km));
			if (falling > 0.01) {
				vec3 rings = air_rings(ground_m, u_planet_time) * falling * max(water_here, shine * mix(0.12, 1.0, pools));
				vec3 re = east_at(up);
				final_nw = normalize(final_nw + (re * rings.x + cross(up, re) * rings.y) * 0.30);
				emit += vec3(0.055, 0.064, 0.072) * rings.z * smoothstep(-0.1, 0.15, dot(up, sun_dir));
			}
		}
		// Land not yet known is washed first, so that the air between lies over the wash too.
		col = region_haze(col, up, v_known, natural_haze);
		distant_air(up, view_ws, view_dist, cam_d_km, aerial_blend, v_air, pbr_mode, col, emit);

		// Subtle dusk glow & night fill.
		float sun_h = dot(up, sun_dir);
		float day_f = smoothstep(-0.12, 0.12, sun_h);
		float night_f = (1.0 - day_f) * day_night;
		// From afar the twilight is the globe's own (tinted by the surface, so the sea stays deep):
		// terrain now streams over every continent and its sea, and a flat glow would show as tiles.
		if (day_night > 0.0 && sun_h > -0.45 && sun_h < 0.45) {
			float air_att = exp(-v_air.x);
			vec3 dusk_near = vec3(0.36, 0.14, 0.025) * (1.0 + 2.0 * v_air.y) * air_att * day_night
				* exp(-pow((sun_h + 0.02) / (0.048 + 0.03 * v_air.y), 2.0)) * 0.16;
			vec3 dusk_globe = vec3(0.42, 0.16, 0.04) * (1.0 + 1.8 * v_air.y) * air_att * mix(vec3(0.18), col, 0.72)
				* day_night * exp(-pow((sun_h + 0.015) / (0.095 + 0.035 * v_air.y), 2.0)) * 0.22;
			emit += mix(dusk_near, dusk_globe, u_zoom_blend);
		}
		if (night_f > 0.001) {
			// Night lights (Capabilities You Can See), as the globe draws them (globe_body): from afar,
			// where the tiles stand in for the globe. Nearer, the settlements are lit themselves.
			if (culture_tex_on > 0.0 && v_lights > 0.02 && night_f > 0.05) {
				emit += night_lights(up, v_lights) * land * night_f * smoothstep(NIGHT_FIELD_KM.x, NIGHT_FIELD_KM.y, cam_d_km);
			}
			emit += (col * night_level * 0.45 + mix(vec3(0.004, 0.007, 0.016), vec3(0.003, 0.005, 0.009), u_air_on)) * night_f;
			// Dark water gives back little of the moon.
			float wet_land = river.wet * river.coverage * land;
			emit += air_moonlight(mix(col, vec3(dot(col, vec3(0.45))), 0.8 * wet_land), dot(final_nw, up)) * mix(1.0, 0.45, wet_land) * night_f;
		}
#ifndef TRUE_COLOUR_ONLY
	} else {
		col = region_haze(overlay_colour(land, v_elev, v_temp, v_precip, ice, v_wind_u, v_rain, v_biome, up, v_current, v_air), up, v_known, natural_haze);
	}
#else
	}
#endif

	col = forecast_paint(col, land, up);
	col = apply_surface_indicators(col, up, emit);

	if (pbr_mode < 0.999) {
		vec3 map_l = normalize(map_light);
		float relief = clamp(1.0 + 2.2 * (dot(final_nw, map_l) - dot(up, map_l)), 0.58, 1.32);
		vec3 even_col = col * relief;
#ifdef TRUE_COLOUR_ONLY
		even_col *= sunlight(1.0, v_air.x, v_air.y);
#else
		if (overlay == 0) {
			even_col *= sunlight(1.0, v_air.x, v_air.y);
		}
#endif
		emit = mix(even_col, emit, pbr_mode);
	}

	// On the very edge of a ridge a pixel's slopes can come out as no number at all, which would
	// show as a black speck against the sky.
	if (!(dot(final_nw, final_nw) > 0.0 && dot(final_nw, final_nw) < 4.0)) final_nw = up;
	if (!(dot(col, vec3(1.0)) >= 0.0 && dot(col, vec3(1.0)) < 100.0)) col = vec3(0.09, 0.09, 0.07);
	if (!(dot(emit, vec3(1.0)) >= 0.0 && dot(emit, vec3(1.0)) < 1e4)) emit = vec3(0.0);
	if (!(rough >= 0.0 && rough <= 1.0)) rough = 0.9;
	NORMAL = normalize((VIEW_MATRIX * vec4(final_nw, 0.0)).xyz);
	ALBEDO = col * pbr_mode;
	ROUGHNESS = rough;
	METALLIC = 0.0;
	SPECULAR = spec * (1.0 - forecast_on);
	AO = ao;
	EMISSION = emit;
}

void light() {
	vec3 glint = vec3(0.0);
	apply_planet_directional_light(
		normalize(sphere_dir), v_air.xy, NORMAL, VIEW, LIGHT, LIGHT_COLOR, ATTENUATION,
		ROUGHNESS, SPECULAR_AMOUNT * (1.0 - forecast_on), DIFFUSE_LIGHT,   // no sun glint on a map
		glint
	);
	// Rough terrain scatters grazing highlights across the canopy. Keep
	// the broad reflection from washing out the slopes facing the sun.
	float scatter = aerial_blend * smoothstep(0.48, 0.88, ROUGHNESS);
	SPECULAR_LIGHT += glint * (1.0 - 0.76 * scatter);
}
