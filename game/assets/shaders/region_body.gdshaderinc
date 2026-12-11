// The close-up regional terrain patch's body, shared by region.gdshader (the
// full ground) and region_plain.gdshader (the Low preset: PLAIN_GROUND).

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/planet_surface.gdshaderinc"
#include "res://assets/shaders/river_water.gdshaderinc"

uniform float tree_density[16];
uniform vec2 forest_handoff_km = vec2(136.0, 200.0);
uniform vec2 boulder_handoff_km = vec2(157.0, 233.0);

varying vec4 v_pack_a;     // elev, smooth_elev, temp, precip
varying vec4 v_pack_b;     // ice, wind_u, wind_v, annual_t
varying vec4 v_pack_c;     // annual_rain, season_ice, pop_density, is_border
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
#define v_is_border v_pack_c.w
// (the river's local km and the current share one varying: the shader is at the 32-varying limit)
varying vec4 v_rc;
#define v_river_km v_rc.xy
#define v_current v_rc.zw
varying vec4 v_air;
// (v_biome, v_life and v_misc carry a fourth lane each: the people's trim colour, blended like the others)
varying vec4 v_biome4;
varying vec4 v_life4;
#define v_biome v_biome4.xyz
#define v_life v_life4.xyz
varying vec4 v_society;
varying vec3 v_bary;       // 3-cell barycentric weights for anti-aliased hex contour lines
#ifndef PLAIN_GROUND
varying vec4 v_ground0;    // A Richer Landscape: the ground kinds of the three cells, blended (kinds 0-3)
varying vec4 v_ground1;    // kinds 4-7
varying vec4 v_ground2;    // kinds 8-10, volcanic influence
#endif
// Peoples You Can Tell Apart: the people (or two, in a shared cell) whose ground this is, from texture H's
// ids, blended by the vertex's three cells: its wall and roof colours (rgb) with the share of the vertex that is
// a people's (a); the roof's alpha holds the field style (0 irregular, 1 strips, 2 grid), weighted the same way.
// (Two varyings only: the shader is at the 32-varying limit.)
uniform sampler2D people_look : source_color, filter_nearest, repeat_disable;  // people_look.gd: bands of 10 rows (wall, roof, ..., style)
uniform float people_on = 0.0;
varying vec4 v_wall_w;
varying vec4 v_roof_w;
varying vec4 v_misc4;      // tree density, herding camps (texture G), slope (m per km), trim blue
#define v_misc v_misc4.xyz
#define v_tree_density v_misc.x
#define v_herds v_misc.y
varying vec3 v_normal;
varying vec3 sphere_dir;

// Adds a texture-H people code's colours and field style, weighted. (The code is the id mod 254, plus 1; 0 none.)
void add_people(float code, float wgt, inout vec4 wall, inout vec4 roof, inout vec3 trim) {
	if (code < 0.5 || people_on <= 0.0 || wgt <= 0.0) return;
	int pid = int(code + 0.5) - 1;
	ivec2 at = ivec2(pid % 256, ((pid / 256) % 4) * 10);
	vec4 w = texelFetch(people_look, at, 0);
	if (w.a < 0.5) return;
	wall += vec4(w.rgb, 1.0) * wgt;
	trim += texelFetch(people_look, at + ivec2(0, 2), 0).rgb * wgt;
	vec2 style = texelFetch(people_look, at + ivec2(0, 9), 0).rg;
	roof += vec4(texelFetch(people_look, at + ivec2(0, 1), 0).rgb, style.x + 2.0 * style.y) * wgt;
}

void vertex() {
	vec4 a = vec4(0.0), b = vec4(0.0), c = vec4(0.0), d = vec4(0.0), e = vec4(0.0);
	vec3 biome = vec3(0.0), life = vec3(0.0);
	vec4 soc = vec4(0.0);
	vec4 p_wall = vec4(0.0), p_roof = vec4(0.0);
	vec3 p_trim = vec3(0.0);
	float pop_d = 0.0, border_f = 0.0, herds = 0.0, trees = 0.0, slope = 0.0;
	vec4 g0 = vec4(0.0), g1 = vec4(0.0), g2 = vec4(0.0);
	for (int i = 0; i < 3; i++) {
		int id = int(CUSTOM0[i] + 0.5);
		float w = CUSTOM1[i];
		vec4 bi = fetch_b(id);
		vec4 ci = fetch_c(id);
		a += w * fetch_a(id);
		b += w * bi;
		c += w * ci;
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
			float flags = round(h_tex.a * 255.0);
			border_f += w * mod(floor(flags / 2.0), 2.0);
			float share = h_tex.g > 0.002 ? 0.5 : 1.0;   // a shared cell: both peoples
			add_people(round(h_tex.r * 255.0), w * share, p_wall, p_roof, p_trim);
			add_people(round(h_tex.g * 255.0), w * 0.5, p_wall, p_roof, p_trim);
		}
	}
	float h = CUSTOM0.w;
	sphere_dir = normalize(VERTEX);
	v_river_km = rivers_on ? river_local(sphere_dir) : vec2(0.0);
	VERTEX = sphere_dir * (1.0 + exaggeration * max(h, ocean_level) / radius_m);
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
	v_life = life;
	v_society = soc;
	v_pop_density = pop_d;
	v_is_border = border_f;
	v_bary = CUSTOM1.xyz;
#ifndef PLAIN_GROUND
	v_ground0 = g0;
	v_ground1 = g1;
	v_ground2 = g2;
#endif
	v_misc = vec3(trees, herds, slope);
	v_biome4.w = p_trim.r;
	v_life4.w = p_trim.g;
	v_misc4.w = p_trim.b;
	v_wall_w = p_wall;
	v_roof_w = p_roof;
	v_normal = NORMAL;
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	if (angle_to(up, region_dir) >= region_edge(up)) discard;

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
		RiverSurface river;
		river.coverage = 0.0;
		river.wet = 0.0;
		river.colour = vec3(0.0);
		river.bank = 0.0;
		float river_aa = clamp(length(fwidth(v_river_km)) * 0.5, 0.012, 0.46);
		if (rivers_on && above > -50.0) {
			river = river_surface(v_river_km, river_aa, above, land, v_misc.z);
		}
		float view_dist = length(VERTEX);
		float cam_d_km = view_dist * radius_m * 0.001;
		// The terrain's own forest and stones take over past the instanced
		// trees' and boulders' far edge (scenery_view sets the handoffs).
		vec2 forest = vec2(smoothstep(0.06, 0.88, v_tree_density) * (1.0 - smoothstep(0.52, 0.85, v_pop_density)),
			smoothstep(forest_handoff_km.x * 0.72, forest_handoff_km.y, cam_d_km) * society_on);
		float boulder_gate = smoothstep(boulder_handoff_km.x * 0.75, boulder_handoff_km.y, cam_d_km);
#ifdef PLAIN_GROUND
		// The Low preset: no kinds and, as on the globe, no fine detail (the
		// literals let the compiler drop those paths).
		GroundMix gm = ground_mix(vec4(0.0), vec4(0.0), vec4(0.0));
		const float detail = 0.0;
#else
		GroundMix gm = ground_mix(v_ground0, v_ground1, v_ground2);
		const float detail = 1.0;
#endif
		// Peoples You Can Tell Apart: whose ground this is (none where nobody lives).
		float people_a = v_wall_w.a;
		vec3 wall_c = v_wall_w.rgb / max(people_a, 1e-3);
		vec3 roof_c = v_roof_w.rgb / max(people_a, 1e-3);
		vec3 trim_c = vec3(v_biome4.w, v_life4.w, v_misc4.w) / max(people_a, 1e-3);
		float style_code = v_roof_w.a / max(people_a, 1e-3);
		// The plough runs along the contour (across the ground's fall); flat land takes a fixed heading.
		vec3 e0 = east_at(region_dir);
		vec3 n0 = cross(region_dir, e0);
		vec3 fall = normalize(v_normal) - up * dot(normalize(v_normal), up);
		vec2 contour = vec2(dot(fall, e0), dot(fall, n0)) * 40.0 + vec2(cos(0.9), sin(0.9));
		vec4 pstyle = vec4(step(0.5, style_code) * step(style_code, 1.5), step(1.5, style_code), atan(contour.y, contour.x) + 1.5708, people_a);
		PlanetSurface surf = evaluate_true_colour_surface(
			up, macro_nw, view_ws, land, v_elev, v_smooth, v_annual_t, v_rain, ice,
			v_current, vec2(v_wind_u, v_wind_v), v_air, v_life, v_society, v_herds, 4200.0,
			forest, river.wet * river.coverage, boulder_gate,
			gm, detail, pstyle
		);
		col = surf.albedo;
		if (people_a > 0.05) {
			// The settled clearing as a roofscape: small plots of the people's roof, wall and trim (its dyes and
			// paint) colours, strongest in the built-up core, a little over all the cleared land, so a town reads
			// as its people's from afar. The lightness of each comes through (greyscale still separates the peoples).
			float clearing = smoothstep(0.03, 0.35, clamp(v_society.g * 1.6, 0.0, 1.0)) * land;
			float core = smoothstep(0.45, 0.95, v_pop_density + 0.35 * clamp(v_society.g, 0.0, 1.0)) * land;
			vec2 lp_town = local_km(up);
			float px_t = max(length(fwidth(lp_town)), 1e-5);
			float plot = hash12(floor(lp_town / 0.8) + 3.1);
			vec3 mean_c = roof_c * 0.35 + wall_c * 0.25 + trim_c * 0.40;
			vec3 plot_c = plot < 0.42 ? roof_c : (plot < 0.68 ? wall_c : trim_c);
			vec3 town = mix(plot_c * mix(0.88, 1.12, hash12(floor(lp_town / 0.8) + 8.3)), mean_c, smoothstep(0.35, 0.9, px_t));
			// Up close the models carry the look (their roofs, walls and banners): the ground's roofscape
			// comes in only as the camera pulls back past the middle zoom, full at the regional one.
			float cover = min(people_a * 2.0, 1.0) * (1.0 - clamp(ice, 0.0, 1.0)) * smoothstep(0.012, 0.035, view_dist);
			col = mix(col, mean_c * 0.9, clearing * 0.20 * cover);
			col = mix(col, town, clamp(core * 0.75, 0.0, 0.8) * cover);
		}
		final_nw = surf.normal_ws;
		rough = surf.roughness;
		spec = surf.specular;
		ao = surf.ao;

		// The banks: a band of wet, darker ground strewn with rounded cobbles,
		// each lit on its sunward side.
#ifndef PLAIN_GROUND
		if (river.bank > 0.001) {
			vec2 lp = local_km(up);
			vec3 grit = ground_noise(lp, 1.8);
			float near = pattern_shown(lp, 0.10);
			float cobble = smoothstep(0.54, 0.62, grit.b) * near;
			vec3 stones = mix(vec3(0.42, 0.40, 0.37), vec3(0.62, 0.60, 0.55), grit.r) * mix(0.8, 1.2, grit.g);
			vec3 wet = col * 0.50 * vec3(0.92, 0.95, 1.0);
			vec3 bank_col = mix(mix(wet, stones * 0.8, 0.25), stones, cobble);
			float b = river.bank * (1.0 - smoothstep(0.35, 0.8, ice));
			col = mix(col, bank_col, b * 0.9);
			rough = mix(rough, 0.50, b * 0.6);
		}
#endif

		if (river.coverage > 0.0) {
			col = mix(col, river.colour, river.coverage);
			float wet = river.coverage * river.wet;
			final_nw = normalize(mix(final_nw, up, wet * 0.9));
			rough = mix(rough, 0.60, wet);
			spec = mix(spec, 0.24, wet);
		}

		// Subtle anti-aliased hex contour lines hugging the exact terrain surface & normal at regional zoom.
		float hex_line = hex_contour_mask(v_bary);
		if (hex_line > 0.001) {
			// A Richer Landscape: on the land itself the grid shows only while a
			// tool that works on districts is armed, or where a people's border
			// runs when seen from farther than the scenery's closest zooms.
			float armed = smoothstep(0.06, 0.15, hex_grid_opacity);
			float px_km = length(fwidth(v_river_km));
			float border = 0.5 * smoothstep(0.2, 0.6, v_is_border) * smoothstep(0.05, 0.12, px_km);
			float ink_strength = hex_grid_opacity * mix(0.28, 1.0, land) * (1.0 + 0.45 * v_is_border) * max(armed, border);
			vec3 contour_ink = mix(col * 0.62, vec3(0.92, 0.86, 0.72), 0.16);
			col = mix(col, contour_ink, hex_line * ink_strength);
		}

		// Subtle atmospheric aerial perspective on distant horizons in close-up view.
		float aerial = smoothstep(0.055, 0.34, view_dist) * (1.0 - u_zoom_blend);
		vec3 sky_haze = sample_ocean_sky(normalize(-view_ws + up * 0.25), up, sun_dir, v_air.x, v_air.y);
		col = mix(col, sky_haze, aerial * 0.28);

		// Subtle dusk glow & night fill.
		float sun_h = dot(up, sun_dir);
		float day_f = smoothstep(-0.12, 0.12, sun_h);
		float night_f = (1.0 - day_f) * day_night;
		vec3 dusk = vec3(0.36, 0.14, 0.025) * (1.0 + 2.0 * v_air.y) * exp(-v_air.x);
		emit += dusk * day_night * exp(-pow((sun_h + 0.02) / (0.048 + 0.03 * v_air.y), 2.0)) * 0.16;
		emit += (col * night_level * 0.45 + vec3(0.004, 0.007, 0.016)) * night_f;
	} else {
		col = overlay_colour(land, v_elev, v_temp, v_precip, ice, v_wind_u, v_rain, v_biome, up, v_current, v_air);
	}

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
