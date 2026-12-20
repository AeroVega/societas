// The close-up regional terrain patch's body, shared by region.gdshader (the
// full ground) and region_plain.gdshader (the Low preset: PLAIN_GROUND).

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/planet_surface.gdshaderinc"
#include "res://assets/shaders/river_water.gdshaderinc"

uniform float tree_density[16];
uniform float mesh_exaggeration;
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
varying vec4 v_biome4;
varying vec4 v_life4;
#define v_biome v_biome4.xyz
#define v_known v_biome4.w
#define v_life v_life4.xyz
instance uniform int tile_face = -1;
instance uniform vec3 tile_anchor;  // planet-space point VERTEX is relative to (RegionView: terrain_tile_anchor)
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
varying vec3 v_misc;      // tree density, herding camps (texture G), slope (m per km)
#define v_tree_density v_misc.x
#define v_herds v_misc.y
varying vec3 v_normal;
varying vec3 sphere_dir;

#include "res://assets/shaders/farmland.gdshaderinc"
#ifdef VALLEY
uniform vec3 valley_center;
uniform vec3 valley_across;
uniform vec3 valley_town;
uniform int lot_count;
uniform vec2 lots[24];

// Compacted earth is part of the surface. The bends start beyond each
// abutment, keeping the first stretch square to the water.
float approach_distance(vec2 p, vec2 end) {
	float turn = 143.0;
	if (p.y < turn && p.x < 42.0) return abs(p.x);
	if (p.x < 85.0 && p.y >= turn) return abs(length(p - vec2(85.0, turn)) - 85.0);
	vec2 a = vec2(85.0, 228.0);
	vec2 ab = end - a;
	float t = clamp(dot(p - a, ab) / dot(ab, ab), 0.0, 1.0);
	float bend = sin(t * 10.0) * 12.0 * sin(t * 3.14159);
	return length(p - a - t * ab - vec2(0.0, bend));
}
#endif

void vertex() {
	vec4 a = vec4(0.0), b = vec4(0.0), c = vec4(0.0), d = vec4(0.0), e = vec4(0.0);
	vec3 biome = vec3(0.0), life = vec3(0.0);
	vec4 soc = vec4(0.0);
	vec4 stain = vec4(0.0);
	v_districts = CUSTOM0.xyz;
	float pop_d = 0.0, lit = 0.0, herds = 0.0, trees = 0.0, slope = 0.0, kn = 0.0;
	vec4 g0 = vec4(0.0), g1 = vec4(0.0), g2 = vec4(0.0);
	for (int i = 0; i < 3; i++) {
		int id = int(CUSTOM0[i] + 0.5);
		float w = CUSTOM1[i];
		vec4 bi = fetch_b(id);
		vec4 ci = fetch_c(id);
		a += w * fetch_a(id);
		b += w * bi;
		c += w * ci;
		kn += w * fetch_known(id);
		slope += w * length(ci.rg);
#ifndef PLAIN_GROUND
		if (ground_on > 0.0) {
			ground_weights(id, w, g0, g1, g2);
		}
#endif
		d += w * fetch_d(id);
		e += w * fetch_e(id);
		life += w * fetch_f(id);
		soc += w * (society_on > 0.0 ? fetch_g(id) : vec4(1.0, 0.0, 1.0, 0.0));
		herds += w * (society_on > 0.0 ? fetch_herds(id) : 0.0);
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
	}
	float h = CUSTOM0.w;
	sphere_dir = normalize(VERTEX + tile_anchor);
	v_river_km = rivers_on ? river_local(sphere_dir) : vec2(0.0);
	// At close range the mesh already has the exact displaced positions, as
	// offsets from the tile's anchor. Add the anchor less the floating origin
	// (both small) before rotating into view. Combining the two transforms
	// first loses sub-metre detail as the camera turns.
	if (exaggeration != mesh_exaggeration) {
		VERTEX = sphere_dir * (1.0 + exaggeration * max(h, ocean_level) / radius_m) - tile_anchor;
	}
	VERTEX += MODEL_MATRIX[3].xyz;
	MODELVIEW_MATRIX = VIEW_MATRIX;
	v_elev = h;
	v_smooth = a.r;
	v_temp = a.g;
	v_precip = a.b;
	v_ice = a.a;
	v_wind_u = b.g;
	v_wind_v = b.b;
	v_annual_t = b.a;
	v_rain = c.b;
	v_current = d.gb;
	v_season = d.a;
	v_air = e;
	v_biome = biome;
	v_known = kn;
	v_life = life;
#ifdef VALLEY
	v_life4.w = CUSTOM1.w;
#endif
	v_society = soc;
	v_stain = stain;
	v_pop_density = pop_d;
	v_lights = lit;
#ifndef PLAIN_GROUND
	v_ground0 = g0;
	v_ground1 = g1;
	v_ground2 = g2;
#endif
	v_misc = vec3(trees, herds, slope);
	v_normal = NORMAL;
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	// Terrain streams over all land whether or not it is known; v_known only washes unknown land.
#ifndef NO_REGION_CUT
	if (known_on <= 0.0 && angle_to(up, region_dir) >= region_edge(up)) discard;
#endif

	float above = v_elev - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	float ice = season_ice(v_ice, v_season, up);
	// Detailed alpine peaks hold snow where the coarser cell mean would not (6.5 K/km lapse rate).
	float peak_t = v_annual_t - 6.5e-3 * max(v_elev - v_smooth, 0.0);
	ice = max(ice, land * smoothstep(0.0, -6.0, peak_t));

	vec3 macro_nw = normalize(mix(up, normalize(v_normal), land));
	vec3 view_ws = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
	float pbr_mode = day_night * float(overlay == 0);

	vec3 col;
	vec3 final_nw = macro_nw;
	float rough = 0.85;
	float spec = 0.20;
	float ao = 1.0;
	vec3 emit = vec3(0.0);

	if (overlay == 0) {
		// What the people made (fields, farmland) shows with what they know; the land itself shows everywhere.
		float known_detail = known_on > 0.0 ? smoothstep(0.05, 0.72, v_known) : 1.0;
		RiverSurface river;
		river.coverage = 0.0;
		river.wet = 0.0;
		river.colour = vec3(0.0);
		river.bank = 0.0;
		float river_aa = clamp(length(fwidth(up)) * (radius_m * 0.001) * 0.5, 0.0002, 1.0);   // half a pixel, km
		if (rivers_on && above > -50.0) {
			river = river_surface(v_river_km, river_aa, above, land, v_misc.z);
#ifdef VALLEY
			// UV.x is signed metres above the wet margin, UV.y the local
			// weathering. Keep the live subpixel line at mapping distances.
			float wet_aa = max(0.15, river_aa * 1000.0);
			float carve = v_life4.w * (1.0 - smoothstep(4.0, 14.0, wet_aa));
			river.coverage *= 1.0 - carve * smoothstep(-wet_aa, wet_aa, UV.x);
			river.colour = mix(river.colour, vec3(0.038, 0.195, 0.163),
				carve * smoothstep(-14.0, 0.0, UV.x) * 0.65);
#endif
		}
		float view_dist = length(VERTEX);
		float cam_d_km = view_dist * radius_m * 0.001;
		// The terrain's own forest and stones take over past the instanced
		// trees' and boulders' far edge (scenery_view sets the handoffs).
		float parcels = 0.0;
		if (society_on > 0.0 && (v_society.g > 0.004 || v_pop_density > 0.62)) parcels = working_land(up);
		vec4 worked = v_society;
		worked.g *= parcels * known_detail;
		float canopy_left = 1.0 - woodland_clearance(v_society.g, v_pop_density, parcels);
		vec2 forest = vec2(smoothstep(0.06, 0.88, v_tree_density) * canopy_left,
			smoothstep(forest_handoff_km.x * 0.72, forest_handoff_km.y, cam_d_km) * society_on);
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
		PlanetSurface surf = evaluate_true_colour_surface(
			up, macro_nw, view_ws, land, v_elev, v_smooth, v_annual_t, v_rain, ice,
			v_current, vec2(v_wind_u, v_wind_v), v_air, v_life, worked,
			forest, river.wet * river.coverage, boulder_gate,
			gm, detail, tile_face
		);
		col = surf.albedo;
		final_nw = surf.normal_ws;
		rough = surf.roughness;
		spec = surf.specular;
		ao = surf.ao;

		// The banks: a band of wet, darker ground strewn with rounded cobbles,
		// each lit on its sunward side.
#ifndef PLAIN_GROUND
		if (river.bank > 0.001) {
			vec2 lp;
			vec3 _e0, _n0;
			cube_local_km(up, tile_face, lp, _e0, _n0);
			// Moist alluvium on the floodplain. Gravel resolves at the water's
			// edge in metres, so it cannot turn into house-sized white slabs.
			vec3 grit = ground_noise(lp, 0.036);
			float cobble = smoothstep(0.53, 0.73, grit.b) * pattern_shown(lp, 0.003);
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
			vec2 lp;
			vec3 _e0, _n0;
			cube_local_km(up, tile_face, lp, _e0, _n0);
			vec3 pigment = v_stain.rgb / v_stain.a;
			vec3 grain = ground_noise(lp, 6.0);
			float bed = abs(fract(v_elev / 135.0 + grain.r * 0.42) - 0.5);
			float seam = 1.0 - smoothstep(0.055, 0.16, bed);
			float wash = smoothstep(0.48, 0.69, grain.r + grain.b * 0.16);
			float patch = mix(seam, wash, smoothstep(0.22, 0.8, pigment.g));
			float show = smoothstep(0.18, 0.76, v_stain.a) * land * (1.0 - ice);
			col = mix(col, pigment * (0.7 + 0.5 * grain.b), show * patch * 0.82);
		}
		float pixel_km = max(0.0001, length(fwidth(up)) * radius_m * 0.0005);
#ifdef VALLEY
		float grade = 1.0 - clamp(dot(up, macro_nw), 0.0, 1.0);
		float cut = v_life4.w * smoothstep(0.018, 0.095, grade) * (1.0 - ice);
		vec3 strata = mix(vec3(0.15, 0.10, 0.072), vec3(0.37, 0.26, 0.17),
			0.54 + (0.17 * sin(v_elev * 8.0) + 0.24 * sin(v_elev * 2.6)) * (1.0 - smoothstep(0.0005, 0.003, pixel_km)));
		col = mix(col, strata, cut * 0.76);
		final_nw = normalize(mix(final_nw, macro_nw, cut * 0.72));
		// Round the steepest facets like the shoulders of the hills.
		final_nw = normalize(mix(final_nw, up, 0.34 * cut));
		float shore = v_life4.w * (1.0 - smoothstep(14.0, 44.0 + UV.y * 18.0, UV.x));
		float layers = sin(v_elev * 28.0 + UV.y * 3.0) * (1.0 - smoothstep(0.0004, 0.002, pixel_km));
		vec3 earth = mix(vec3(0.078, 0.050, 0.038), vec3(0.32, 0.204, 0.113),
			smoothstep(0.0, 16.0, UV.x) + UV.y * 0.46 + layers * 0.09);
		col = mix(col, earth, shore * (0.66 + 0.25 * cut));
#endif
		if (society_on > 0.0 && known_detail > 0.001 && land > 0.0 && (v_society.g > 0.0 || v_herds > 0.0)) {
			float show = land * known_detail * (1.0 - smoothstep(0.02, 0.4, ice)) * (1.0 - river.bank);
#ifdef VALLEY
			show *= 1.0 - v_life4.w * max(smoothstep(0.006, 0.021, grade),
				1.0 - smoothstep(46.0, 83.0 + UV.y * 24.0, UV.x));
#endif
			col = mix(col, farmland(col, up, pixel_km, v_elev, v_annual_t, v_rain, v_misc.z), show);
		}
#ifdef VALLEY
		float contact = 0.0;
		if (v_life4.w > 0.0) {
			vec3 along = cross(valley_across, valley_center);
			vec3 local = (up - valley_center) * radius_m;
			vec2 p = vec2(dot(local, along), dot(local, valley_across));
			vec3 to_town = (valley_town - valley_center) * radius_m;
			vec2 town = vec2(dot(to_town, along), dot(to_town, -valley_across));
			float road = p.y < 0.0 ? approach_distance(vec2(p.x, -p.y), town)
				: abs(p.x - 0.44 * max(p.y - 110.0, 0.0) * smoothstep(110.0, 450.0, p.y));
			float aa = max(0.45, pixel_km * 1000.0);
			float apron = 1.0 - smoothstep(3.0, 9.0 + aa, road);
			float bed = 1.0 - smoothstep(3.0 - aa, 3.5 + aa, road);
			float wear = smoothstep(65.0, 72.0, abs(p.y)) * smoothstep(4.0, 18.0, length(local - to_town))
				* (1.0 - smoothstep(650.0, 1300.0, p.y));
			col = mix(col, vec3(0.31, 0.218, 0.122), apron * wear * 0.67);
			col = mix(col, vec3(0.37, 0.25, 0.135), bed * wear * 0.93);
			// Soft contact under the five bays and occupied plots. Use the
			// same sun as the cascades, which lose metre-scale shadows here.
			vec2 light_slope = vec2(dot(sun_dir, along), dot(sun_dir, valley_across)) / max(0.2, dot(up, sun_dir));
			vec2 deck = p + light_slope * clamp(7.0 - UV.x * 0.4, 0.0, 7.0);
			contact = (1.0 - smoothstep(2.7, 5.0 + aa, abs(deck.x))) * (1.0 - smoothstep(54.0, 72.0, abs(deck.y)));
			vec2 plot = p - vec2(town.x, -town.y);
			if (length(plot) < 116.0 && aa < 4.0) {
				for (int i = 0; i < lot_count; i++) {
					vec2 base = plot - lots[i];
					vec2 shadow = light_slope * 5.0;
					float t = clamp(-dot(base, shadow) / max(0.01, dot(shadow, shadow)), 0.0, 1.0);
					contact = max(contact, 1.0 - smoothstep(1.9, 5.6 + aa, length(base + t * shadow)));
				}
			}
			contact *= 1.0 - smoothstep(1.2, 4.0, aa);
		}
#endif
		if (river.coverage > 0.0) {
			col = mix(col, river.colour, river.coverage);
			float wet = river.coverage * river.wet;
			final_nw = normalize(mix(final_nw, up, wet * 0.9));
			rough = mix(rough, 0.60, wet);
			spec = mix(spec, 0.24, wet);
		}
#ifdef VALLEY
		col *= mix(vec3(1.0), vec3(0.38, 0.46, 0.57), contact);
#endif

		// Grain, clumps of grass and exposed earth at walking scale.
		// Use a metre-scale repeat here so the last five octaves of
		// camera travel never resolve into a single terrain texel.
#ifndef PLAIN_GROUND
		if (cam_d_km < 7.0 && land > 0.0) {
			vec2 local;
			vec3 east, north;
			cube_local_km(up, tile_face, local, east, north);
			vec3 tuft = ground_noise(local, 0.16);
			vec3 dust = ground_noise(local, 0.034);
			float grain = (tuft.r - 0.5) * 0.65 + (dust.b - 0.5) * 0.36;
			float weight = land * (1.0 - smoothstep(0.8, 7.0, cam_d_km)) * (1.0 - river.coverage);
			col *= 1.0 + (grain - 0.12) * weight;
		}
#endif

		// Subtle atmospheric aerial perspective on distant horizons in close-up view.
		float aerial = smoothstep(0.055, 0.34, view_dist) * (1.0 - u_zoom_blend);
		if (aerial > 0.001) {
			vec3 sky_haze = sample_ocean_sky(normalize(-view_ws + up * 0.25), up, sun_dir, v_air.x, v_air.y);
			col = mix(col, sky_haze, aerial * 0.28);
		}

		// Subtle dusk glow & night fill.
		float sun_h = dot(up, sun_dir);
		float day_f = smoothstep(-0.12, 0.12, sun_h);
		float night_f = (1.0 - day_f) * day_night;
		// From afar the twilight is the globe's own (tinted by the surface, so the sea stays deep):
		// terrain now streams over every continent and its sea, and a flat glow would show as tiles.
		vec3 dusk = vec3(0.36, 0.14, 0.025) * (1.0 + 2.0 * v_air.y) * exp(-v_air.x);
		vec3 dusk_near = dusk * day_night * exp(-pow((sun_h + 0.02) / (0.048 + 0.03 * v_air.y), 2.0)) * 0.16;
		vec3 dusk_globe = vec3(0.42, 0.16, 0.04) * (1.0 + 1.8 * v_air.y) * exp(-v_air.x) * mix(vec3(0.18), col, 0.72)
			* day_night * exp(-pow((sun_h + 0.015) / (0.095 + 0.035 * v_air.y), 2.0)) * 0.22;
		emit += mix(dusk_near, dusk_globe, u_zoom_blend);
		// Night lights (Capabilities You Can See), as the globe draws them (globe_body): from afar,
		// where the tiles stand in for the globe, and fainter regionally, where the villages' own lamps take over.
		if (culture_tex_on > 0.0 && v_lights > 0.02 && night_f > 0.05) {
			emit += night_lights(up, v_lights) * land * night_f * mix(0.35, 1.0, u_zoom_blend);
		}
		emit += (col * night_level * 0.45 + vec3(0.004, 0.007, 0.016)) * night_f;
	} else {
		col = overlay_colour(land, v_elev, v_temp, v_precip, ice, v_wind_u, v_rain, v_biome, up, v_current, v_air);
	}

	col = region_haze(col, up, v_known);
	col = apply_surface_indicators(col, up, emit);

	if (pbr_mode < 0.999) {
		vec3 map_l = normalize(map_light);
		float relief = clamp(1.0 + 2.2 * (dot(final_nw, map_l) - dot(up, map_l)), 0.58, 1.32);
		vec3 even_col = col * relief;
		if (overlay == 0) {
			even_col *= sunlight(1.0, v_air.x, v_air.y);
		}
		emit = mix(even_col, emit, pbr_mode);
	}

	NORMAL = normalize((VIEW_MATRIX * vec4(final_nw, 0.0)).xyz);
	ALBEDO = col * pbr_mode;
	ROUGHNESS = rough;
	METALLIC = 0.0;
	SPECULAR = spec;
	AO = ao;
	EMISSION = emit;
}

void light() {
	apply_planet_directional_light(
		normalize(sphere_dir), v_air.xy, NORMAL, VIEW, LIGHT, LIGHT_COLOR, ATTENUATION,
		ROUGHNESS, SPECULAR_AMOUNT, DIFFUSE_LIGHT, SPECULAR_LIGHT
	);
}
