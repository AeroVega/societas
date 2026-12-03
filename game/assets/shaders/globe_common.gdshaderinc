// Shared by the smooth globe (globe.gdshader) and the crisp developer-mode
// globe (globe_cells.gdshader): the data textures, the overlay colours and
// the lighting. Colours come from scripts/palette.gd as uniforms, the one
// palette the legends read too.

uniform sampler2D data_a : filter_nearest, repeat_disable;  // elevation m, temperature C, precipitation mm/yr, ice
uniform sampler2D data_b : filter_nearest, repeat_disable;  // biome id, wind east, wind north, annual temperature C
uniform sampler2D data_c : filter_nearest, repeat_disable;  // slope east, slope north (m/km), annual precipitation mm/yr, cradle
uniform int tex_width = 2048;
uniform float ocean_level = 0.0;
uniform float radius_m = 6371000.0;
uniform float exaggeration = 30.0;
uniform int overlay = 0;            // 0 true colour, 1 temperature, 2 rainfall, 3 biomes, 4 winds, 5 ice, 6 cradles
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;      // 1: show the terminator, 0: even lighting
uniform float night_level = 0.2;
uniform vec3 map_light = vec3(0.4, 0.6, 0.7);
uniform vec3 cursor_dir = vec3(0.0, 1.0, 0.0);
uniform float cursor_angle = 0.0;   // radians; 0 hides the ring
uniform float cursor_width = 0.004;
uniform vec3 cursor_color : source_color = vec3(1.0);  // amber when gravity limits the stroke
uniform int selected_cell = -1;
uniform vec3 life_dir = vec3(0.0, 1.0, 0.0);  // where first life appeared
uniform float life_marker = 0.0;              // ring radius in radians; 0 hides it
uniform float life_pulse = 0.0;               // 0 to 1, animates the ring

// The palette (scripts/palette.gd).
uniform float temp_stops[8];
uniform vec4 temp_colors[8];
uniform float rain_stops[8];
uniform vec4 rain_colors[8];
uniform vec4 biome_colors[15];
uniform vec4 tc_rock_dry;
uniform vec4 tc_rock_wet;
uniform vec4 tc_rock_high;
uniform vec4 tc_rock_peak;
uniform vec4 tc_snow;
uniform vec4 tc_sea_shallow;
uniform vec4 tc_sea_deep;
uniform vec4 tc_sea_ice;
uniform vec4 wind_sea;
uniform vec4 wind_land;
uniform vec4 wind_easterly;
uniform vec4 wind_westerly;
uniform vec4 ice_sea;
uniform vec4 ice_land;
uniform vec4 ice_ice;
uniform float cradle_stops[4];
uniform vec4 cradle_colors[4];
uniform vec4 cradle_base;
uniform vec4 life_ring;

ivec2 texel(int id) { return ivec2(id % tex_width, id / tex_width); }
vec4 fetch_a(int id) { return texelFetch(data_a, texel(id), 0); }
vec4 fetch_b(int id) { return texelFetch(data_b, texel(id), 0); }
vec4 fetch_c(int id) { return texelFetch(data_c, texel(id), 0); }

float surface_m(int id) { return max(fetch_a(id).r, ocean_level); }

vec3 temperature_color(float t) {
	if (t <= temp_stops[0]) return temp_colors[0].rgb;
	for (int i = 1; i < 8; i++) {
		if (t <= temp_stops[i]) {
			return mix(temp_colors[i - 1].rgb, temp_colors[i].rgb, (t - temp_stops[i - 1]) / (temp_stops[i] - temp_stops[i - 1]));
		}
	}
	return temp_colors[7].rgb;
}

vec3 rain_color(float p) {
	if (p <= rain_stops[0]) return rain_colors[0].rgb;
	for (int i = 1; i < 8; i++) {
		if (p <= rain_stops[i]) {
			return mix(rain_colors[i - 1].rgb, rain_colors[i].rgb, (p - rain_stops[i - 1]) / (rain_stops[i] - rain_stops[i - 1]));
		}
	}
	return rain_colors[7].rgb;
}

// Cradles: low coast glows by how good a cradle its region is (0.05 to 1);
// 0 is not low coast. Interpolated, the glow fades away from the coast.
vec3 cradle_color(float v) {
	if (v <= cradle_stops[0]) return cradle_colors[0].rgb;
	for (int i = 1; i < 4; i++) {
		if (v <= cradle_stops[i]) {
			return mix(cradle_colors[i - 1].rgb, cradle_colors[i].rgb, (v - cradle_stops[i - 1]) / (cradle_stops[i] - cradle_stops[i - 1]));
		}
	}
	return cradle_colors[3].rgb;
}

// True colour: what the surface is made of right now, from the simulation.
// Sea by depth, with sea ice; bare rock by wetness (annual rain) and height;
// snow and ice on top. No greens: there is no life yet.
vec3 sea_colour(float elev, float ice) {
	float d = clamp((ocean_level - elev) / 5000.0, 0.0, 1.0);
	vec3 sea = mix(tc_sea_shallow.rgb, tc_sea_deep.rgb, sqrt(d));
	return mix(sea, tc_sea_ice.rgb, clamp(ice, 0.0, 1.0));
}

vec3 land_colour(float elev, float annual_rain, float ice) {
	float h = max(elev - ocean_level, 0.0);
	float wet = smoothstep(150.0, 2500.0, annual_rain);
	vec3 rock = mix(tc_rock_dry.rgb, tc_rock_wet.rgb, wet);
	rock = mix(rock, tc_rock_high.rgb, smoothstep(300.0, 2500.0, h));
	rock = mix(rock, tc_rock_peak.rgb, smoothstep(2500.0, 5500.0, h));
	return mix(rock, tc_snow.rgb, clamp(ice, 0.0, 1.0));
}

// The overlay colour from a point's values. `land` is 1 on land, 0 at sea,
// and in between across an antialiased coastline. `biome` is the biome's
// colour (categories blend as colours, never as numbers).
vec3 overlay_colour(float land, float elev, float temp, float precip, float ice, float wind_u, float annual_rain,
		vec3 biome, float cradle) {
	vec3 col;
	if (overlay == 6) {
		// The land and sea dimmed, so the coasts that could hold life stand out.
		vec3 base = mix(sea_colour(elev, ice), land_colour(elev, annual_rain, ice), land);
		base = mix(cradle_base.rgb, base, 0.25);
		return mix(base, cradle_color(cradle), smoothstep(0.01, 0.12, cradle));
	} else if (overlay == 1) {
		col = temperature_color(temp);
	} else if (overlay == 2) {
		col = rain_color(precip);
	} else if (overlay == 3) {
		col = biome;
	} else if (overlay == 4) {
		vec3 base = mix(wind_sea.rgb, wind_land.rgb, land);
		vec3 hue = wind_u < 0.0 ? wind_easterly.rgb : wind_westerly.rgb;
		col = mix(base, hue, clamp(abs(wind_u) / 8.0, 0.0, 1.0));
	} else if (overlay == 5) {
		col = mix(mix(ice_sea.rgb, ice_land.rgb, land), ice_ice.rgb, clamp(ice, 0.0, 1.0));
	} else {
		return mix(sea_colour(elev, ice), land_colour(elev, annual_rain, ice), land);
	}
	// In data overlays, keep the coastline readable.
	return col * mix(0.88, 1.0, land);
}

vec3 biome_colour(float id) { return biome_colors[clamp(int(id + 0.5), 0, 14)].rgb; }

// The colour of one whole cell (developer mode's crisp cells).
vec3 cell_color(int id) {
	vec4 a = fetch_a(id);
	vec4 b = fetch_b(id);
	vec4 c = fetch_c(id);
	float land = a.r > ocean_level ? 1.0 : 0.0;
	return overlay_colour(land, a.r, a.g, a.b, a.a, b.g, c.b, biome_colour(b.r), c.a);
}

// Lighting shared by both globes: relief from the surface normal (world
// space), the day-night terminator, and the brush ring.
vec3 lit(vec3 col, vec3 nw, vec3 up) {
	vec3 light = normalize(mix(map_light, sun_dir, day_night));
	float relief = clamp(1.0 + 2.2 * (dot(nw, light) - dot(up, light)), 0.55, 1.35);
	float sun_h = dot(up, sun_dir);
	float day = mix(1.0, smoothstep(-0.12, 0.10, sun_h), day_night);
	col *= mix(night_level, 1.0, day) * relief;
	if (cursor_angle > 0.0) {
		float ang = acos(clamp(dot(up, cursor_dir), -1.0, 1.0));
		float ring = 1.0 - smoothstep(0.0, cursor_width, abs(ang - cursor_angle));
		col = mix(col, cursor_color, ring * 0.85);
	}
	if (life_marker > 0.0) {
		// Where life began: a ring that breathes outward, and a bright core.
		float ang = acos(clamp(dot(up, life_dir), -1.0, 1.0));
		float r = life_marker * (0.6 + 0.4 * life_pulse);
		float ring = 1.0 - smoothstep(0.0, life_marker * 0.18, abs(ang - r));
		float core = 1.0 - smoothstep(0.0, life_marker * 0.3, ang);
		col = mix(col, life_ring.rgb, max(ring * (1.0 - 0.5 * life_pulse), core) * 0.9);
	}
	return col;
}
