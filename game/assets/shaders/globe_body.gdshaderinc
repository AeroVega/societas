// Shared body for globe.gdshader (with region_cut discard) and globe_solid.gdshader
// (compiled without discard for Part 1, Planet View, and outer Part 2 tiles so
// Early-Z and depth-only prepass / directional shadow passes stay active).

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/planet_surface.gdshaderinc"
#include "res://assets/shaders/wonders.gdshaderinc"

varying vec4 v_pack_a;     // elevation, temperature, precipitation, ice
varying vec3 v_pack_b;     // wind east, annual precipitation, seasonal ice range
varying vec4 v_pack_c;     // annual rainfall before change, unused, annual temp, wind north
#define v_elev v_pack_a.x
#define v_temp v_pack_a.y
#define v_precip v_pack_a.z
#define v_ice v_pack_a.w
#define v_wind_u v_pack_b.x
#define v_rain v_pack_b.y
#define v_season v_pack_b.z
#define v_rain_before v_pack_c.x
#define v_annual_t v_pack_c.z
#define v_wind_v v_pack_c.w
varying vec2 v_slope;      // m per km, east and north
varying vec2 v_current;    // ocean current m/s, east and north
varying vec4 v_air;        // ash, haze, steam, current heat
#ifndef TRUE_COLOUR_ONLY
varying vec3 v_biome;
#endif
varying vec3 v_life;       // life arrival, potential cover, wet ground
varying vec4 v_society;    // soil water, fields, crop, flood

varying vec3 v_culture;    // pop density (0..1), frontier/war flag intensity, night lights (0..1)
varying vec4 v_ground;     // A Richer Landscape: the cell's bare ground (colour, rock share; ground_far)
varying vec4 v_lake;       // Lakes & inland seas: surface_m, salinity, log10(area_km2), presence
varying float v_known;     // Known-land mask (0 unknown, 0.25..1.0 known)
varying vec4 v_marks;      // lava, how fresh, ejecta, the ground's tone (ground_marks)
varying vec3 sphere_dir;

void vertex() {
	int id = int(CUSTOM0.x + 0.5);
	vec4 a = fetch_a(id);
	vec4 b = fetch_b(id);
#ifdef TRUE_COLOUR_ONLY
	bool deep_sea = a.r < ocean_level - 50.0;
	vec4 c = a.r < ocean_level - 4000.0 ? vec4(0.0) : fetch_c(id);  // the slope off a steep coast shapes the shoreline
	vec4 d = (a.r < ocean_level + 50.0 || abs(season_cos) + u_snow_behind > 0.0001) ? fetch_d(id) : vec4(0.0);
	vec4 lk = deep_sea ? vec4(0.0) : fetch_lake(id);
	v_air = air_tex_on > 0.0 ? fetch_e(id) : vec4(0.0);
#else
	vec4 c = fetch_c(id);
	vec4 d = fetch_d(id);
	vec4 lk = fetch_lake(id);
	v_air = fetch_e(id);
#endif
	sphere_dir = normalize(VERTEX);
	float disp_h = (lk.a > 0.5) ? max(a.r, lk.r) : a.r;
	VERTEX = sphere_dir * (1.0 + exaggeration * max(disp_h, ocean_level) / radius_m);
	vec3 east = east_at(sphere_dir);
	vec3 north = cross(sphere_dir, east);
	NORMAL = normalize(sphere_dir - exaggeration * 1e-3 * (c.r * east + c.g * north));
	v_elev = a.r;
#ifndef TRUE_COLOUR_ONLY
	v_temp = a.g;
	v_precip = a.b;
#else
	v_temp = 0.0;
	v_precip = 0.0;
#endif
	v_ice = a.a;
	v_wind_u = b.g;
	v_wind_v = b.b;
	v_rain = c.b;
	v_slope = c.rg;
	v_current = d.gb;
	v_season = d.a;
	v_rain_before = ripple > 0.0 ? texelFetch(ripple_base, texel(id), 0).b : 0.0;
#ifndef TRUE_COLOUR_ONLY
	v_biome = biome_colour(b.r);
#endif
	v_life = life_of(id);
#ifdef TRUE_COLOUR_ONLY
	v_society = (!deep_sea && society_on > 0.0) ? fetch_g(id) : vec4(1.0, 0.0, 1.0, 0.0);
	if (!deep_sea && culture_tex_on > 0.0) {
		vec4 h = fetch_h(id);
		float flags = round(h.a * 255.0);
		float is_border = mod(floor(flags / 2.0), 2.0);
		v_culture = vec3(h.b, is_border, h.g);
	} else {
		v_culture = vec3(0.0);
	}
	v_annual_t = b.a;
	v_ground = vec4(0.0);
	if (!deep_sea && ground_on > 0.0) {
		vec4 g0 = vec4(0.0), g1 = vec4(0.0), g2 = vec4(0.0);
		ground_weights(id, 1.0, g0, g1, g2);
		v_ground = ground_far(g0, g1, g2, b.a, c.b);
	}
#else
	v_society = society_on > 0.0 ? fetch_g(id) : vec4(1.0, 0.0, 1.0, 0.0);

	if (culture_tex_on > 0.0) {
		vec4 h = fetch_h(id);
		float flags = round(h.a * 255.0);
		float is_border = mod(floor(flags / 2.0), 2.0);
		v_culture = vec3(h.b, is_border, h.g);
	} else {
		v_culture = vec3(0.0);
	}
	v_annual_t = b.a;
	v_ground = vec4(0.0);
	if (ground_on > 0.0) {
		vec4 g0 = vec4(0.0), g1 = vec4(0.0), g2 = vec4(0.0);
		ground_weights(id, 1.0, g0, g1, g2);
		v_ground = ground_far(g0, g1, g2, b.a, c.b);
	}
#endif
	v_known = fetch_known(id);
	v_marks = fetch_marks(id);
	v_lake = lk;
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	vec3 life_here = life_front(v_life, up);
#ifndef NO_REGION_CUT
	if (in_region_cut(up)) discard;
#endif

	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	float elev = v_elev;
	float ice = season_ice(v_ice, v_season, up);
	float snow_lies = ice;
	float pack_raw = ice;
	if (ice > 0.02 && ice < 0.98) ice = smoothstep(0.32, 0.68, ice + (0.36 * edge_wander(up) + 0.55 * relief_noise(up * radius_m * 0.001 / 380.0).x) * (1.0 - pow(abs(2.0 * ice - 1.0), 4.0)));
	bool charted = relief_chart_on > 0.0;   // (off only until the planet's chart is drawn)
	Relief relief;
	float above = elev - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	vec3 macro_nw = normalize(up - exaggeration * 1e-3 * (v_slope.x * east + v_slope.y * north));
	if (charted) {
		relief = terrain_relief(up, 0.0, 0.0);
		land = relief_land(relief);
		above = relief_above(relief, land);
		// (low down the open sea has its cells' depth, as the streamed ground beside it has)
		if (land < 0.5) above = mix(min(v_elev - ocean_level, -1.0), above, smoothstep(130.0, 340.0, length(VERTEX) * radius_m * 0.001));
		elev = ocean_level + above;
		macro_nw = relief_normal(up, relief, exaggeration);
	}
	vec3 view_ws = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);

#ifdef TRUE_COLOUR_ONLY
	float pbr_mode = day_night;
#else
	float pbr_mode = day_night * float(overlay == 0);
#endif
	pbr_mode *= 1.0 - forecast_on;   // the preview is read as a map: evenly lit
	vec3 col;
	vec3 final_nw = macro_nw;
	float rough = 0.85;
	float spec = 0.20;
	float ao = 1.0;
	vec3 emit = vec3(0.0);

#ifndef TRUE_COLOUR_ONLY
	if (overlay == 0) {
#else
	{
#endif
		float cam_d_km = length(VERTEX) * radius_m * 0.001;
		float drawn = charted ? land : 0.0;   // land painted from the chart
		float own = charted ? 0.0 : land;
		// Charted land fully replaces the old surface. At a shoreline the
		// fractional coverage still needs the ocean underneath.
		col = vec3(0.0);
		if (drawn < 1.0) {
			PlanetSurface surf = evaluate_true_colour_surface(
				up, macro_nw, view_ws, own, elev, elev, v_annual_t, v_rain, ice,
				v_current, vec2(v_wind_u, v_wind_v), v_air, life_here, v_society, vec2(0.0), 0.0,
				0.0, ground_mix_far(v_ground, ground_on), 0.0, -1
			);
			col = regional_colour(surf.albedo, up, macro_nw, own, above, ice, cam_d_km);
			final_nw = surf.normal_ws;
			rough = surf.roughness;
			spec = surf.specular;
			ao = surf.ao;
			orbit_look(up, macro_nw, own, above, ice, pack_raw, v_annual_t, barren(life_here.x), cam_d_km, col, final_nw, rough, spec);
		}
		if (drawn > 0.0) {
			vec3 ground, lie;
			float snow, ground_rough;
			float grown = smoothstep(0.02, 0.55, life_here.y) * life_shown(life_here.x, 30.0);
			snow_lies = max(snow_lies, smoothstep(60.0, -40.0, v_elev - ocean_level) * smoothstep(1.0, -3.0, v_annual_t));
			paint_far_land(up, relief, v_annual_t, v_rain, snow_lies, grown, grown * smoothstep(700.0, 1500.0, v_rain),
				vec4(v_ground.rgb, ground_on), ground, snow, ground_rough, lie);
			ground = with_society(ground, 1.0 - snow, v_society);
			ground = far_rivers(ground, up, relief, snow, cam_d_km, 240.0);
			drawn = mix(drawn, 1.0, smoothstep(0.5, 0.9, min(ice, snow)));   // (snow runs on from the shore over the ice: no line between them)
			col = mix(col, ground, drawn);
			final_nw = normalize(mix(final_nw, normalize(macro_nw - 0.012 * lie), drawn));
			rough = mix(rough, ground_rough, drawn);
			spec = mix(spec, mix(0.08, 0.22, snow), drawn);
			ao = 1.0;
		}
		paint_marks(up, land, v_marks, smoothstep(0.02, 0.55, life_here.y) * life_shown(life_here.x, 30.0), ice, cam_d_km,
			col, rough, spec, emit);

		// Lakes, inland seas, and dry salt pans: their edge runs half way between a wet cell and a dry one.
		if (lake_on > 0.0 && land > 0.001 && v_lake.a > 0.02) {
			bool pan = v_lake.a <= 0.25;
			float ragged = 0.30 * (value_noise(up * radius_m * 0.00006) - 0.5);
			apply_lake_surface(up, view_ws, vec2(v_wind_u, v_wind_v), v_air, ice,
				charted ? (pan ? (relief.pan - 0.5 + ragged) * 28.0 : relief.lake_km) : ((pan ? v_lake.a * 4.0 : v_lake.a) - 0.5 + ragged) * 28.0, charted ? 34.0 * max(relief.lake_km, 0.0) : v_lake.r - v_elev,
				vec4(v_lake.rgb, pan ? 0.25 : 1.0), land,
				col, final_nw, rough, spec);
		}

		if (wonder_count > 0) {
			WonderLook look = WonderLook(col, final_nw, rough, spec, vec3(0.0));
			paint_wonder(up, view_ws, vec2(0.0), length(fwidth(up)) * radius_m * 0.7, 0.0, 0.0, max(ice, snow_lies), v_air, land, look);
			col = look.colour;
			final_nw = look.normal_ws;
			rough = look.rough;
			spec = look.spec;
			emit += look.emit;
		}

		// Erupting provinces: dark basalt + HDR lava fissures that bloom softly at night.
		float sun_h = dot(up, sun_dir);
		float day_f = smoothstep(-0.12, 0.12, sun_h);
		float night_f = (1.0 - day_f) * day_night;
		if (lava_count > 0) {
			vec4 lava = lava_at(up);
			col = mix(col, vec3(0.06, 0.055, 0.05), lava.w * land);
			emit += lava.rgb * mix(0.65, 1.35, night_f);
		}
		if (molten > 0.0) {
			vec4 melt = molten_at(up);
			col = mix(col, vec3(0.045, 0.036, 0.032), melt.w);
			rough = mix(rough, 0.8, melt.w);
			spec = mix(spec, 0.1, melt.w);
			emit += melt.rgb * mix(0.30, 1.0, sqrt(clamp(dot(up, view_ws), 0.0, 1.0)));
		}

		// The open sea beyond the streamed terrain lies in the same air as the terrain beside it.
		// Land not yet known is washed first, so that the air between lies over the wash too.
		col = region_haze(col, up, v_known, 0.0);
		distant_air(up, view_ws, length(VERTEX), cam_d_km, 0.0, v_air, pbr_mode, col, emit);

		// Soft warm twilight band along the terminator (tinted by surface luminance so ocean stays deep).
		if (day_night > 0.0 && sun_h > -0.45 && sun_h < 0.45) {
			vec3 dusk = vec3(0.42, 0.16, 0.04) * (1.0 + 1.8 * v_air.y) * exp(-v_air.x);
			float dusk_env = day_night * exp(-pow((sun_h + 0.015) / (0.095 + 0.035 * v_air.y), 2.0));
			emit += dusk * mix(vec3(0.18), col, 0.72) * dusk_env * 0.22;
		}

		if (night_f > 0.001) {
			// Night-side lights (globe_common's night_lights).
			if (culture_tex_on > 0.0 && v_culture.z > 0.02 && night_f > 0.05) {
				emit += night_lights(up, v_culture.z) * land * night_f * smoothstep(NIGHT_FIELD_KM.x, NIGHT_FIELD_KM.y, cam_d_km);
			}

			// Faint starlight silhouette on the night side so continents stay legible.
			emit += (col * night_level * 0.45 + vec3(0.004, 0.007, 0.016)) * night_f;
		}
#ifndef TRUE_COLOUR_ONLY
	} else {
		col = region_haze(overlay_colour(land, elev, v_temp, v_precip, ice, v_wind_u, v_rain, v_biome, up, v_current, v_air), up, v_known, 0.0);
	}
#else
	}
#endif

	// Rainfall shift ripple on land.
#ifdef TRUE_COLOUR_ONLY
	if (ripple > 0.0 && hardship_delta_amount <= 0.001) col = mix(col, ripple_colour(col, v_rain, v_rain_before), land);
#else
	if (overlay != 7 && hardship_delta_amount <= 0.001) col = mix(col, ripple_colour(col, v_rain, v_rain_before), land);
#endif
	col = hardship_ripple(col, land, up);
	col = forecast_paint(col, land, up);
	// Tool & problem indicators.
	col = apply_surface_indicators(col, up, emit);

	// In data overlays or even-lighting mode (pbr_mode == 0), output clean map relief via emission.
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

	NORMAL = normalize((VIEW_MATRIX * vec4(final_nw, 0.0)).xyz);
	ALBEDO = col * pbr_mode;
	ROUGHNESS = rough;
	METALLIC = 0.0;
	SPECULAR = spec * (1.0 - forecast_on);
	AO = ao;
	EMISSION = emit;
}

void light() {
	apply_planet_directional_light(
		normalize(sphere_dir), v_air.xy, NORMAL, VIEW, LIGHT, LIGHT_COLOR, ATTENUATION,
		ROUGHNESS, SPECULAR_AMOUNT * (1.0 - forecast_on), DIFFUSE_LIGHT,   // no sun glint on a map
		SPECULAR_LIGHT
	);
}
