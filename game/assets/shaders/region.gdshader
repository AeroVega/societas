// Close-up terrain over the land the species knows (sprint 5). The core
// builds the patch: each vertex carries the three globe cells around it and
// their weights (CUSTOM0.xyz and CUSTOM1.xyz), so it reads the same data
// textures as the globe and its colours match; its height (CUSTOM0.w) adds
// seeded detail to the cells' smooth surface. Past the ragged edge of the
// known land it gives way to the globe (globe.gdshader cuts the same edge).
shader_type spatial;
render_mode unshaded, cull_back, depth_draw_opaque;

#include "res://assets/shaders/globe_common.gdshaderinc"

varying float v_elev;
varying float v_smooth;   // the cells' own interpolated height, under the detail
varying float v_temp;
varying float v_precip;
varying float v_ice;
varying float v_wind_u;
varying float v_rain;
varying float v_annual_t;
varying vec2 v_current;
varying float v_season;
varying vec4 v_air;
varying vec3 v_biome;
varying vec3 v_life;
varying vec4 v_society;
varying vec3 v_normal;
varying vec3 sphere_dir;

void vertex() {
	vec4 a = vec4(0.0), b = vec4(0.0), c = vec4(0.0), d = vec4(0.0), e = vec4(0.0);
	vec3 biome = vec3(0.0), life = vec3(0.0);
	vec4 soc = vec4(0.0);
	for (int i = 0; i < 3; i++) {
		int id = int(CUSTOM0[i] + 0.5);
		float w = CUSTOM1[i];
		vec4 bi = fetch_b(id);
		a += w * fetch_a(id);
		b += w * bi;
		c += w * fetch_c(id);
		d += w * fetch_d(id);
		e += w * fetch_e(id);
		life += w * fetch_f(id);
		soc += w * (society_on > 0.0 ? fetch_g(id) : vec4(1.0, 0.0, 1.0, 0.0));
		biome += w * biome_colour(bi.r);
	}
	float h = CUSTOM0.w;
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * (1.0 + exaggeration * max(h, ocean_level) / radius_m);
	v_elev = h;
	v_smooth = a.r;
	v_temp = a.g;
	v_precip = a.b;
	v_ice = a.a;
	v_wind_u = b.g;
	v_annual_t = b.a;
	v_rain = c.b;
	v_current = d.gb;
	v_season = d.a;
	v_air = e;
	v_biome = biome;
	v_life = life;
	v_society = soc;
	v_normal = NORMAL;
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	if (angle_to(up, region_dir) >= region_edge(up)) discard;
	float above = v_elev - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	float ice = season_ice(v_ice, v_season, up);
	// The detail's own peaks hold snow where the cells' mean would not: the
	// air cools 6.5 K for every kilometre the detail rises above it.
	float peak_t = v_annual_t - 6.5e-3 * max(v_elev - v_smooth, 0.0);
	ice = max(ice, land * smoothstep(0.0, -6.0, peak_t));
	vec3 col = overlay_colour(land, v_elev, v_temp, v_precip, ice, v_wind_u, v_rain, v_biome, 0.0, up, v_current, v_air);
	if (overlay == 0) col = with_life(col, land, v_life, v_annual_t, v_rain, ice);
	if (overlay == 0) col = with_society(col, land * (1.0 - ice), v_society, up, 4200.0);
	// Steep ground shows bare rock through its cover.
	vec3 nw = normalize(v_normal);
	float steep = 1.0 - smoothstep(0.80, 0.97, dot(nw, up));
	col = mix(col, mix(tc_rock_high.rgb, tc_rock_wet.rgb, 0.5), steep * 0.6 * land * float(overlay == 0));
	// Close up, the ground breaks into patches: groves, clearings, scree
	// (painterly texture on the cells' colour, fixed in place like the detail).
	if (overlay == 0) {
		float patches = fbm(up * 2600.0, 3) * 0.7 + value_noise(up * 9000.0) * 0.3;
		col *= mix(1.0, 0.86 + 0.28 * patches, land);
	}
	col = lit(col, mix(up, nw, land), up, v_air.xy);
	ALBEDO = col;
}
