// Planetary globe spatial shader (Godot 4.7 Forward+):
//   - World-space triplanar FastNoiseLite terrain + smooth biome/slope blending
//   - Bathymetric Beer-Lambert ocean, animated dual-layer ripples, Fresnel sky
//     reflections, and organic shoreline foam
//   - Physically plausible DirectionalLight3D with soft PCF shadows & GGX glint
//   - Seamless fallback to crisp map-lit data overlays (overlay != 0)
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/planet_surface.gdshaderinc"

varying vec4 v_pack_a;     // elevation, temperature, precipitation, ice
varying vec3 v_pack_b;     // wind east, annual precipitation, seasonal ice range
varying vec4 v_pack_c;     // annual rainfall before change, selected, annual temp, wind north
#define v_elev v_pack_a.x
#define v_temp v_pack_a.y
#define v_precip v_pack_a.z
#define v_ice v_pack_a.w
#define v_wind_u v_pack_b.x
#define v_rain v_pack_b.y
#define v_season v_pack_b.z
#define v_rain_before v_pack_c.x
#define v_selected v_pack_c.y
#define v_annual_t v_pack_c.z
#define v_wind_v v_pack_c.w
varying vec2 v_slope;      // m per km, east and north
varying vec2 v_current;    // ocean current m/s, east and north
varying vec4 v_air;        // ash, haze, steam, current heat
varying vec3 v_biome;
varying vec3 v_life;       // life arrival, potential cover, wet ground
varying vec4 v_society;    // soil water, fields, crop, flood
varying float v_herds;     // sprint 10: herding camps (texture G)
varying vec2 v_culture;    // pop density (0..1), frontier/war flag intensity
varying vec4 v_ground;     // A Richer Landscape: the cell's bare ground (colour, rock share; ground_far)
varying vec3 sphere_dir;

void vertex() {
	int id = int(CUSTOM0.x + 0.5);
	vec4 a = fetch_a(id);
	vec4 b = fetch_b(id);
	vec4 c = fetch_c(id);
	vec4 d = fetch_d(id);
	v_air = fetch_e(id);
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * (1.0 + exaggeration * max(a.r, ocean_level) / radius_m);
	vec3 east = east_at(sphere_dir);
	vec3 north = cross(sphere_dir, east);
	NORMAL = normalize(sphere_dir - exaggeration * 1e-3 * (c.r * east + c.g * north));
	v_elev = a.r;
	v_temp = a.g;
	v_precip = a.b;
	v_ice = a.a;
	v_wind_u = b.g;
	v_wind_v = b.b;
	v_rain = c.b;
	v_slope = c.rg;
	v_current = d.gb;
	v_season = d.a;
	v_rain_before = texelFetch(ripple_base, texel(id), 0).b;
	v_biome = biome_colour(b.r);
	v_selected = id == selected_cell ? 1.0 : 0.0;
	v_life = fetch_f(id);
	v_society = society_on > 0.0 ? fetch_g(id) : vec4(1.0, 0.0, 1.0, 0.0);
	v_herds = society_on > 0.0 ? fetch_herds(id) : 0.0;
	if (culture_tex_on > 0.0) {
		vec4 h = fetch_h(id);
		float flags = round(h.a * 255.0);
		float is_border = mod(floor(flags / 2.0), 2.0);
		v_culture = vec2(h.b, is_border);
	} else {
		v_culture = vec2(0.0);
	}
	v_annual_t = b.a;
	v_ground = vec4(0.0);
	if (ground_on > 0.0) {
		vec4 g0 = vec4(0.0), g1 = vec4(0.0), g2 = vec4(0.0);
		ground_weights(id, 1.0, g0, g1, g2);
		v_ground = ground_far(g0, g1, g2, b.a, c.b);
	}
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	if (in_region_cut(up)) discard;

	float above = v_elev - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	float ice = season_ice(v_ice, v_season, up);
	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	vec3 macro_nw = normalize(up - exaggeration * 1e-3 * (v_slope.x * east + v_slope.y * north));
	vec3 view_ws = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);

	float pbr_mode = day_night * float(overlay == 0);
	vec3 col;
	vec3 final_nw = macro_nw;
	float rough = 0.85;
	float spec = 0.20;
	float ao = 1.0;
	vec3 emit = vec3(0.0);

	if (overlay == 0) {
		PlanetSurface surf = evaluate_true_colour_surface(
			up, macro_nw, view_ws, land, v_elev, v_elev, v_annual_t, v_rain, ice,
			v_current, vec2(v_wind_u, v_wind_v), v_air, v_life, v_society, v_herds, 1400.0, vec2(0.0), 0.0,
			0.0, ground_mix_far(v_ground, ground_on), 0.0, vec4(0.0)
		);
		col = surf.albedo;
		final_nw = surf.normal_ws;
		rough = surf.roughness;
		spec = surf.specular;
		ao = surf.ao;

		// Erupting provinces: dark basalt + HDR lava fissures that bloom softly at night.
		vec4 lava = lava_at(up);
		col = mix(col, vec3(0.06, 0.055, 0.05), lava.w * land);
		float sun_h = dot(up, sun_dir);
		float day_f = smoothstep(-0.12, 0.12, sun_h);
		float night_f = (1.0 - day_f) * day_night;
		emit += lava.rgb * mix(0.65, 1.35, night_f);

		// Soft warm twilight band along the terminator (tinted by surface luminance so ocean stays deep).
		vec3 dusk = vec3(0.42, 0.16, 0.04) * (1.0 + 1.8 * v_air.y) * exp(-v_air.x);
		float dusk_env = day_night * exp(-pow((sun_h + 0.015) / (0.095 + 0.035 * v_air.y), 2.0));
		emit += dusk * mix(vec3(0.18), col, 0.72) * dusk_env * 0.22;

		// Night-side civilization hearth lights driven by zero-alloc GPU culture texture H.
		if (culture_tex_on > 0.0 && v_culture.x > 0.02 && night_f > 0.05) {
			float cluster = smoothstep(0.45, 0.88, value_noise(up * 520.0));
			float lights = pow(v_culture.x, 1.3) * (0.45 + 0.55 * cluster) * land * night_f;
			emit += vec3(1.15, 0.72, 0.30) * lights * 0.65;
		}

		// Faint starlight silhouette on the night side so continents stay legible.
		emit += (col * night_level * 0.45 + vec3(0.004, 0.007, 0.016)) * night_f;
	} else {
		col = overlay_colour(land, v_elev, v_temp, v_precip, ice, v_wind_u, v_rain, v_biome, up, v_current, v_air);
	}

	// Rainfall shift ripple on land.
	if (overlay != 7 && hardship_delta_amount <= 0.001) col = mix(col, ripple_colour(col, v_rain, v_rain_before), land);
	col = hardship_ripple(col, land, up);
	// Selected hex highlight.
	col = mix(col, vec3(1.0, 0.95, 0.55), 0.55 * smoothstep(0.35, 0.9, v_selected));
	// Region haze & refined compass ring outside the known land.
	col = region_haze(col, up);
	// Tool & problem indicators.
	col = apply_surface_indicators(col, up, emit);

	// In data overlays or even-lighting mode (pbr_mode == 0), output clean map relief via emission.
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
