// Hex-sphere globe. The mesh is one fan per cell on the unit sphere; every
// vertex carries up to three cell ids (CUSTOM0.xyz). Elevation and climate
// come from two data textures indexed by cell id, so overlays switch by
// changing `overlay` and terrain edits only update the textures.
shader_type spatial;
render_mode unshaded, cull_back, depth_draw_opaque;

uniform sampler2D data_a : filter_nearest, repeat_disable;  // elevation m, temperature C, precipitation mm/yr, ice
uniform sampler2D data_b : filter_nearest, repeat_disable;  // biome id, wind east, wind north, annual temperature C
uniform int tex_width = 2048;
uniform float ocean_level = 0.0;
uniform float radius_m = 6371000.0;
uniform float exaggeration = 30.0;
uniform int overlay = 0;            // 0 terrain, 1 temperature, 2 rainfall, 3 biomes, 4 winds, 5 ice
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;      // 1: show the terminator, 0: even lighting
uniform float night_level = 0.2;
uniform vec3 map_light = vec3(0.4, 0.6, 0.7);
uniform vec3 cursor_dir = vec3(0.0, 1.0, 0.0);
uniform float cursor_angle = 0.0;   // radians; 0 hides the ring
uniform float cursor_width = 0.004;
uniform vec3 cursor_color : source_color = vec3(1.0);  // amber when gravity limits the stroke
uniform int selected_cell = -1;

varying flat int cell_id;
varying vec3 sphere_dir;

vec4 fetch_a(int id) { return texelFetch(data_a, ivec2(id % tex_width, id / tex_width), 0); }
vec4 fetch_b(int id) { return texelFetch(data_b, ivec2(id % tex_width, id / tex_width), 0); }

float surface_m(int id) { return max(fetch_a(id).r, ocean_level); }

void vertex() {
	int i0 = int(CUSTOM0.x + 0.5);
	int i1 = int(CUSTOM0.y + 0.5);
	int i2 = int(CUSTOM0.z + 0.5);
	// Corners average their three cells, so the surface has no cracks.
	float h = (surface_m(i0) + surface_m(i1) + surface_m(i2)) / 3.0;
	cell_id = i0;  // flat: the fan's first vertex (its center) wins
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * (1.0 + exaggeration * h / radius_m);
}

vec3 ramp(float x, float[8] stops, vec3[8] colors, int count) {
	if (x <= stops[0]) return colors[0];
	for (int i = 1; i < count; i++) {
		if (x <= stops[i]) {
			float t = (x - stops[i - 1]) / (stops[i] - stops[i - 1]);
			return mix(colors[i - 1], colors[i], t);
		}
	}
	return colors[count - 1];
}

vec3 temperature_color(float t) {
	float s[8] = float[8](-45.0, -25.0, -10.0, 0.0, 10.0, 20.0, 30.0, 42.0);
	vec3 c[8] = vec3[8](vec3(0.20, 0.10, 0.42), vec3(0.17, 0.33, 0.72), vec3(0.45, 0.68, 0.88),
		vec3(0.93, 0.95, 0.95), vec3(0.98, 0.86, 0.48), vec3(0.95, 0.58, 0.22), vec3(0.80, 0.22, 0.13),
		vec3(0.45, 0.05, 0.10));
	return ramp(t, s, c, 8);
}

vec3 rain_color(float p) {
	float s[8] = float[8](0.0, 150.0, 400.0, 800.0, 1400.0, 2200.0, 3500.0, 6000.0);
	vec3 c[8] = vec3[8](vec3(0.78, 0.62, 0.42), vec3(0.88, 0.80, 0.56), vec3(0.80, 0.86, 0.55),
		vec3(0.55, 0.76, 0.45), vec3(0.27, 0.62, 0.42), vec3(0.14, 0.50, 0.58), vec3(0.12, 0.32, 0.62),
		vec3(0.16, 0.14, 0.50));
	return ramp(p, s, c, 8);
}

vec3 biome_color(int b) {
	vec3 c[15] = vec3[15](
		vec3(0.16, 0.32, 0.55),  // ocean
		vec3(0.84, 0.91, 0.96),  // sea ice
		vec3(0.96, 0.97, 1.00),  // ice sheet
		vec3(0.62, 0.66, 0.58),  // tundra
		vec3(0.24, 0.42, 0.34),  // boreal forest
		vec3(0.66, 0.62, 0.55),  // cold desert
		vec3(0.82, 0.74, 0.55),  // temperate desert
		vec3(0.72, 0.77, 0.43),  // grassland
		vec3(0.31, 0.56, 0.29),  // temperate forest
		vec3(0.15, 0.45, 0.33),  // temperate rainforest
		vec3(0.93, 0.80, 0.52),  // hot desert
		vec3(0.76, 0.68, 0.40),  // shrubland
		vec3(0.78, 0.73, 0.33),  // savanna
		vec3(0.42, 0.62, 0.22),  // tropical seasonal forest
		vec3(0.10, 0.42, 0.16)); // tropical rainforest
	return c[clamp(b, 0, 14)];
}

// Physical map of a lifeless world: sea by depth, bare rock by height and
// wetness, snow and ice on top.
vec3 terrain_color(float elev, float rain, float ice) {
	if (elev <= ocean_level) {
		float d = clamp((ocean_level - elev) / 5000.0, 0.0, 1.0);
		vec3 sea = mix(vec3(0.30, 0.56, 0.68), vec3(0.07, 0.18, 0.38), sqrt(d));
		return mix(sea, vec3(0.86, 0.92, 0.97), clamp(ice, 0.0, 1.0));
	}
	float h = elev - ocean_level;
	vec3 low = vec3(0.66, 0.53, 0.38);
	vec3 high = vec3(0.52, 0.46, 0.40);
	vec3 peak = vec3(0.74, 0.72, 0.70);
	vec3 rock = mix(low, high, smoothstep(0.0, 2500.0, h));
	rock = mix(rock, peak, smoothstep(2500.0, 5500.0, h));
	rock *= mix(1.06, 0.70, smoothstep(150.0, 2500.0, rain));  // wet ground is darker
	return mix(rock, vec3(0.95, 0.96, 0.98), clamp(ice, 0.0, 1.0));
}

void fragment() {
	vec4 a = fetch_a(cell_id);
	vec4 b = fetch_b(cell_id);
	float elev = a.r;
	bool sea = elev <= ocean_level;
	vec3 col;
	if (overlay == 1) {
		col = temperature_color(a.g);
	} else if (overlay == 2) {
		col = rain_color(a.b);
	} else if (overlay == 3) {
		col = biome_color(int(b.r + 0.5));
	} else if (overlay == 4) {
		float u = b.g;
		vec3 base = sea ? vec3(0.20, 0.24, 0.30) : vec3(0.34, 0.32, 0.30);
		vec3 hue = u < 0.0 ? vec3(0.25, 0.65, 0.70) : vec3(0.90, 0.58, 0.30);
		col = mix(base, hue, clamp(abs(u) / 8.0, 0.0, 1.0));
	} else if (overlay == 5) {
		vec3 base = sea ? vec3(0.09, 0.15, 0.26) : vec3(0.30, 0.28, 0.26);
		col = mix(base, vec3(0.96, 0.98, 1.0), clamp(a.a, 0.0, 1.0));
	} else {
		col = terrain_color(elev, a.b, a.a);
	}
	// In data overlays, keep the coastline readable.
	if (overlay != 0 && sea) col *= 0.88;

	// Relief: facet normal from screen derivatives, compared with the sphere.
	vec3 nv = normalize(cross(dFdx(VERTEX), dFdy(VERTEX)));
	if (dot(nv, VERTEX) > 0.0) nv = -nv;
	vec3 nw = normalize((INV_VIEW_MATRIX * vec4(nv, 0.0)).xyz);
	vec3 up = normalize(sphere_dir);
	vec3 light = normalize(mix(map_light, sun_dir, day_night));
	float relief = clamp(1.0 + 2.2 * (dot(nw, light) - dot(up, light)), 0.55, 1.35);
	float sun_h = dot(up, sun_dir);
	float day = mix(1.0, smoothstep(-0.12, 0.10, sun_h), day_night);
	float lit = mix(night_level, 1.0, day);
	col *= lit * relief;

	if (cell_id == selected_cell) col = mix(col, vec3(1.0, 0.95, 0.55), 0.55);
	if (cursor_angle > 0.0) {
		float ang = acos(clamp(dot(up, cursor_dir), -1.0, 1.0));
		float ring = 1.0 - smoothstep(0.0, cursor_width, abs(ang - cursor_angle));
		col = mix(col, cursor_color, ring * 0.85);
	}
	ALBEDO = col;
}
