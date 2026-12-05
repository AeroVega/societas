// The globe as the player sees it: no visible hexes. The mesh joins cell
// centers in triangles (one per cell corner) and each vertex is one cell.
// The cells' values (elevation, temperature, rain, ice, wind, slope)
// interpolate across each triangle and every pixel is coloured from them, so
// the coastline is the smooth sea-level contour of the interpolated terrain,
// antialiased to a soft edge, and colour edges are gradients. Biomes, being
// categories, blend their colours instead of their numbers.
shader_type spatial;
render_mode unshaded, cull_back, depth_draw_opaque;

#include "res://assets/shaders/globe_common.gdshaderinc"

// Scalars travel packed four to a varying (Godot allows 32 varyings).
varying vec4 v_pack_a;     // elevation, temperature, precipitation, ice
varying vec4 v_pack_b;     // wind east, annual precipitation, cradle, seasonal ice range
varying vec3 v_pack_c;     // annual rainfall before the last change, selected, annual temperature
#define v_elev v_pack_a.x
#define v_temp v_pack_a.y
#define v_precip v_pack_a.z
#define v_ice v_pack_a.w
#define v_wind_u v_pack_b.x
#define v_rain v_pack_b.y         // annual precipitation, for wetness
#define v_cradle v_pack_b.z       // 0 off low coast; 0.05 to 1 by the region's cradle score
#define v_season v_pack_b.w       // seasonal range of the ice cover
#define v_rain_before v_pack_c.x  // annual rainfall before the last change (the ripple)
#define v_selected v_pack_c.y
#define v_annual_t v_pack_c.z
varying vec2 v_slope;      // m per km, east and north
varying vec2 v_current;    // ocean current m/s, east and north
varying vec4 v_air;        // ash, haze, steam, the current's heat
varying vec3 v_biome;
varying vec3 v_life;       // life's arrival, its cover, wet ground (texture F)
varying vec4 v_society;    // soil water, fields, crop, flood (texture G, Part 2)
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
	v_elev = a.r;
	v_temp = a.g;
	v_precip = a.b;
	v_ice = a.a;
	v_wind_u = b.g;
	v_rain = c.b;
	v_cradle = c.a;
	v_slope = c.rg;
	v_current = d.gb;
	v_season = d.a;
	v_rain_before = texelFetch(ripple_base, texel(id), 0).b;
	v_biome = biome_colour(b.r);
	v_selected = id == selected_cell ? 1.0 : 0.0;
	v_life = fetch_f(id);
	v_society = society_on > 0.0 ? fetch_g(id) : vec4(1.0, 0.0, 1.0, 0.0);
	v_annual_t = b.a;
}

void fragment() {
	// In the close-up view the region's own patch draws the known land.
	if (in_region_cut(normalize(sphere_dir))) discard;
	// Land where the interpolated terrain stands above the sea, blended over
	// about a pixel so the coast is soft but never stair-stepped.
	float above = v_elev - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	vec3 up = normalize(sphere_dir);
	float ice = season_ice(v_ice, v_season, up);
	vec3 col = overlay_colour(land, v_elev, v_temp, v_precip, ice, v_wind_u, v_rain, v_biome, v_cradle, up, v_current, v_air);
	if (overlay == 0) col = with_life(col, land, v_life, v_annual_t, v_rain, ice);
	if (overlay == 0) col = with_society(col, land * (1.0 - ice), v_society, up, 1400.0);
	// Erupting provinces: dark fresh basalt, and fissures that glow by night.
	vec4 lava = overlay == 0 ? lava_at(up) : vec4(0.0);
	col = mix(col, vec3(0.07, 0.065, 0.06), lava.w * land);
	// The surface normal from the interpolated slope (smooth, unlike facets).
	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	vec3 nw = normalize(up - exaggeration * 1e-3 * (v_slope.x * east + v_slope.y * north));
	// The ripple shows on land, where a new rain shadow or a wetter coast matters.
	col = mix(col, ripple_colour(col, v_rain, v_rain_before), land);
	col = lit(col, nw, up, v_air.xy);
	float night = 1.0 - smoothstep(-0.12, 0.10, dot(up, sun_dir)) * day_night;
	col += lava.rgb * mix(0.55, 1.0, night);
	// Sunlight glinting off open water on the day side.
	if (day_night > 0.0 && overlay == 0) {
		vec3 view_w = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
		float glint = pow(max(dot(reflect(-sun_dir, up), view_w), 0.0), 260.0);
		col += vec3(1.0, 0.93, 0.8) * glint * 0.45 * day_night * (1.0 - land) * (1.0 - ice);
	}
	col = mix(col, vec3(1.0, 0.95, 0.55), 0.55 * smoothstep(0.35, 0.9, v_selected));
	ALBEDO = region_haze(col, up);
}
