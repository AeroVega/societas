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

varying float v_elev;
varying float v_temp;
varying float v_precip;
varying float v_ice;
varying float v_wind_u;
varying float v_rain;      // annual precipitation, for wetness
varying float v_cradle;    // 0 off low coast; 0.05 to 1 by the region's cradle score
varying vec2 v_slope;      // m per km, east and north
varying vec3 v_biome;
varying float v_selected;
varying vec3 sphere_dir;

void vertex() {
	int id = int(CUSTOM0.x + 0.5);
	vec4 a = fetch_a(id);
	vec4 b = fetch_b(id);
	vec4 c = fetch_c(id);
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
	v_biome = biome_colour(b.r);
	v_selected = id == selected_cell ? 1.0 : 0.0;
}

void fragment() {
	// Land where the interpolated terrain stands above the sea, blended over
	// about a pixel so the coast is soft but never stair-stepped.
	float above = v_elev - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	vec3 col = overlay_colour(land, v_elev, v_temp, v_precip, v_ice, v_wind_u, v_rain, v_biome, v_cradle);
	vec3 up = normalize(sphere_dir);
	// The surface normal from the interpolated slope (smooth, unlike facets).
	vec3 east = cross(vec3(0.0, 1.0, 0.0), up);
	east = length(east) < 1e-4 ? vec3(1.0, 0.0, 0.0) : normalize(east);
	vec3 north = cross(up, east);
	vec3 nw = normalize(up - exaggeration * 1e-3 * (v_slope.x * east + v_slope.y * north));
	col = lit(col, nw, up);
	col = mix(col, vec3(1.0, 0.95, 0.55), 0.55 * smoothstep(0.35, 0.9, v_selected));
	ALBEDO = col;
}
